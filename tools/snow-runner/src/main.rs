// Copyright (C) 2026  Jonathan Pepin
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Exécutant sans fenêtre de Snow (snow_core v1.5.0) pour les essais Mamba.
// Démarre un Macintosh émulé sur des copies de travail des disques, recueille
// la sortie des ports série, et s'arrête sur un marqueur, un délai ou un
// nombre de cycles. Produit au besoin une capture d'écran, l'historique des
// traps système et une capture réseau de la carte DaynaPORT.

use std::fs::{self, File};
use std::io::Write;
use std::path::{Path, PathBuf};
use std::process::ExitCode;
use std::time::{Duration, Instant};

use anyhow::{Context, Result, bail};
use clap::Parser;
use snow_core::cpu_m68k::cpu::SystrapHistoryEntry;
use snow_core::emulator::Emulator;
use snow_core::emulator::comm::{EmulatorCommand, EmulatorEvent, EmulatorSpeed, EmulatorStatus};
use snow_core::mac::MacModel;
use snow_core::mac::scc::SccCh;
use snow_core::mac::scsi::ethernet::EthernetLinkType;
use snow_core::renderer::DisplayBuffer;
use snow_core::tickable::{Tickable, Ticks};

#[derive(Parser)]
#[command(about = "Exécutant sans fenêtre de Snow pour les essais Mamba")]
struct Args {
    /// ROM du Macintosh ; le modèle est déduit de son empreinte
    #[arg(long)]
    rom: PathBuf,

    /// Modèle imposé (Plus, SE, SeFdhd, MacIIx, SE30…)
    #[arg(long)]
    model: Option<MacModel>,

    /// Disque SCSI « ID=image » ; l'image est copiée dans --work-dir
    #[arg(long = "hdd", value_parser = parse_hdd)]
    hdds: Vec<(usize, PathBuf)>,

    /// Dossier des copies de travail et des produits
    #[arg(long)]
    work_dir: PathBuf,

    /// Carte DaynaPORT en NAT à cet ID SCSI
    #[arg(long)]
    ethernet: Option<usize>,

    /// Capture pcap du trafic de la carte DaynaPORT
    #[arg(long, requires = "ethernet")]
    pcap: Option<PathBuf>,

    /// Date et heure de l'horloge, « AAAA-MM-JJ HH:MM:SS »
    #[arg(long)]
    datetime: Option<String>,

    /// Délai maximal, en secondes de temps réel
    #[arg(long, default_value_t = 120)]
    seconds: u64,

    /// Nombre maximal de cycles émulés
    #[arg(long)]
    cycles: Option<Ticks>,

    /// Arrêt dès que la sortie du port modem (canal A) contient ce texte
    #[arg(long)]
    until: Option<String>,

    /// Capture d'écran PNG de la dernière image
    #[arg(long)]
    screenshot: Option<PathBuf>,

    /// Historique des traps système, écrit en fin d'exécution
    #[arg(long)]
    traps: Option<PathBuf>,

    /// Vitesse précise du matériel plutôt que maximale
    #[arg(long)]
    accurate: bool,
}

fn parse_hdd(s: &str) -> Result<(usize, PathBuf), String> {
    let (id, path) = s.split_once('=').ok_or("format attendu : ID=image")?;
    let id: usize = id.parse().map_err(|_| "ID SCSI invalide")?;
    if id > 6 {
        return Err("ID SCSI entre 0 et 6".into());
    }
    Ok((id, PathBuf::from(path)))
}

#[derive(PartialEq)]
enum Outcome {
    Marker,
    Limit,
    Timeout,
    Stopped,
}

fn main() -> ExitCode {
    env_logger::Builder::from_default_env()
        .filter_level(log::LevelFilter::Warn)
        .init();
    match run(Args::parse()) {
        Ok(Outcome::Marker | Outcome::Limit) => ExitCode::SUCCESS,
        Ok(Outcome::Timeout) => ExitCode::from(2),
        Ok(Outcome::Stopped) => ExitCode::from(3),
        Err(e) => {
            eprintln!("snow-runner : {e:#}");
            ExitCode::from(1)
        }
    }
}

fn run(args: Args) -> Result<Outcome> {
    fs::create_dir_all(&args.work_dir)?;
    let rom = fs::read(&args.rom).with_context(|| format!("ROM {}", args.rom.display()))?;
    let model = match args.model {
        Some(m) => m,
        None => MacModel::detect_from_rom(&rom).context("modèle non reconnu d'après la ROM")?,
    };

    let (mut emulator, frame_recv) = Emulator::new(&rom, &[], model)?;
    let cmd = emulator.create_cmd_sender();
    let events = emulator.create_event_recv();

    // Snow écrit dans l'image par mmap : jamais d'image d'origine attachée.
    for (id, image) in &args.hdds {
        let copy = args.work_dir.join(format!("scsi{id}.img"));
        fs::copy(image, &copy).with_context(|| format!("copie de {}", image.display()))?;
        emulator.load_hdd_image(&copy, *id)?;
        println!("scsi{id} : {} (copie de {})", copy.display(), image.display());
    }
    if let Some(id) = args.ethernet {
        emulator.attach_ethernet(id);
        cmd.send(EmulatorCommand::EthernetSetLink(id, EthernetLinkType::NAT))?;
        if let Some(pcap) = &args.pcap {
            cmd.send(EmulatorCommand::EthernetStartCapture(id, pcap.clone()))?;
        }
    }
    if let Some(dt) = &args.datetime {
        let dt = chrono::NaiveDateTime::parse_from_str(dt, "%Y-%m-%d %H:%M:%S")
            .context("date attendue « AAAA-MM-JJ HH:MM:SS »")?;
        emulator.set_datetime(dt);
    }
    if args.traps.is_some() {
        cmd.send(EmulatorCommand::SetSystrapHistory(true))?;
    }
    cmd.send(EmulatorCommand::Run)?;
    let speed = if args.accurate { EmulatorSpeed::Accurate } else { EmulatorSpeed::Uncapped };
    cmd.send(EmulatorCommand::SetSpeed(speed))?;

    let mut serial = [
        File::create(args.work_dir.join("serie-a.log"))?,
        File::create(args.work_dir.join("serie-b.log"))?,
    ];
    let mut modem_text = Vec::<u8>::new();
    let mut last_frame: Option<DisplayBuffer> = None;
    let mut last_traps: Vec<SystrapHistoryEntry> = Vec::new();
    let mut last_status: Option<Box<EmulatorStatus>> = None;
    let deadline = Duration::from_secs(args.seconds);
    let start = Instant::now();

    let outcome = loop {
        emulator.tick(1, ())?;
        if let Some(buf) = frame_recv.lock().unwrap().take() {
            last_frame = Some(buf);
        }
        let mut stopped = false;
        while let Ok(event) = events.try_recv() {
            match event {
                EmulatorEvent::SccTransmitData(ch, data) => {
                    serial[ch as usize].write_all(&data)?;
                    if ch == SccCh::A {
                        modem_text.extend_from_slice(&data);
                    }
                }
                EmulatorEvent::SystrapHistory(history) => last_traps = history,
                EmulatorEvent::Status(status) => {
                    stopped = !status.running && status.cycles > 100;
                    last_status = Some(status);
                }
                EmulatorEvent::UserMessage(kind, msg) => eprintln!("snow ({kind:?}) : {msg}"),
                _ => (),
            }
        }
        if let Some(marker) = &args.until
            && contains(&modem_text, marker.as_bytes())
        {
            break Outcome::Marker;
        }
        if stopped {
            break Outcome::Stopped;
        }
        if args.cycles.is_some_and(|c| emulator.get_cycles() >= c) {
            break Outcome::Limit;
        }
        if start.elapsed() >= deadline {
            break if args.until.is_some() { Outcome::Timeout } else { Outcome::Limit };
        }
    };

    let elapsed = start.elapsed().as_secs_f64();
    let cycles = emulator.get_cycles();
    println!(
        "modèle {model:?} ; {cycles} cycles en {elapsed:.2} s ; issue : {}",
        match outcome {
            Outcome::Marker => "marqueur trouvé",
            Outcome::Limit => "limite atteinte",
            Outcome::Timeout => "délai dépassé sans marqueur",
            Outcome::Stopped => "émulateur arrêté",
        }
    );
    if let Some(status) = &last_status {
        let r = &status.regs;
        println!("PC {:08X} SR {:?} A7 {:08X}", r.pc, r.sr, r.isp);
        println!("D {:08X?}", r.d);
        println!("A {:08X?}", r.a);
    }
    if let (Some(path), Some(frame)) = (&args.screenshot, last_frame) {
        write_png(path, frame)?;
        println!("capture : {}", path.display());
    }
    if let Some(path) = &args.traps {
        let mut out = File::create(path)?;
        for entry in &last_traps {
            writeln!(out, "{:>12} {:08X} {:04X}", entry.cycles, entry.pc, entry.trap)?;
        }
        println!("traps : {} entrées dans {}", last_traps.len(), path.display());
    }
    if let (Some(id), Some(_)) = (args.ethernet, &args.pcap) {
        cmd.send(EmulatorCommand::EthernetStopCapture(id))?;
        emulator.tick(1, ())?;
    }
    if outcome == Outcome::Stopped {
        bail_if_breakpoint(&last_status)?;
    }
    Ok(outcome)
}

fn contains(haystack: &[u8], needle: &[u8]) -> bool {
    !needle.is_empty() && haystack.windows(needle.len()).any(|w| w == needle)
}

fn write_png(path: &Path, frame: DisplayBuffer) -> Result<()> {
    let (w, h) = (u32::from(frame.width()), u32::from(frame.height()));
    let mut encoder = png::Encoder::new(File::create(path)?, w, h);
    encoder.set_color(png::ColorType::Rgba);
    encoder.set_depth(png::BitDepth::Eight);
    encoder.write_header()?.write_image_data(&frame.into_inner())?;
    Ok(())
}

/// Un arrêt non demandé vient d'un point d'arrêt ou d'une erreur du cœur.
fn bail_if_breakpoint(status: &Option<Box<EmulatorStatus>>) -> Result<()> {
    if let Some(s) = status
        && !s.breakpoints.is_empty()
    {
        bail!("arrêt sur point d'arrêt à PC {:08X}", s.regs.pc);
    }
    Ok(())
}
