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
use snow_core::cpu_m68k::cpu::{Breakpoint, BusBreakpoint, SystrapHistoryEntry};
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

    /// Disquette insérée dans le lecteur interne (lecture seule)
    #[arg(long)]
    floppy: Option<PathBuf>,

    /// N'insérer la disquette qu'après ce texte sur le port modem ; sinon dès le
    /// départ, où la ROM tente d'y démarrer et éjecte un disque illisible
    #[arg(long, requires = "floppy")]
    floppy_after: Option<String>,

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

    /// Point d'arrêt traceur (hexadécimal) : registres, bloc pointé par A0 et
    /// sommet de pile relevés dans arrets.log, puis reprise automatique
    #[arg(long = "break", value_parser = parse_addr)]
    breaks: Vec<u32>,

    /// Point d'arrêt traceur sur lecture ou écriture d'une adresse (hexadécimal)
    #[arg(long = "watch", value_parser = parse_addr)]
    watches: Vec<u32>,

    /// Nombre d'arrêts relevés avant de retirer les points d'arrêt
    #[arg(long, default_value_t = 200)]
    break_max: usize,

    /// Vidage mémoire en fin d'exécution, « ADRESSE,LONGUEUR » en hexadécimal ;
    /// écrit memoire-ADRESSE.bin dans --work-dir
    #[arg(long = "dump", value_parser = parse_range)]
    dumps: Vec<(u32, usize)>,

    /// Vidage indirect « ADRESSE,DÉCALAGE,LONGUEUR » : p = long en ADRESSE,
    /// q = long en p + DÉCALAGE (signé), puis LONGUEUR octets en q ; écrit
    /// memoire-deref-ADRESSE.bin. Sert à lire le journal de MambaTrace
    /// (« 3F2,-4,LONGUEUR » : pointeur rangé juste avant le crochet ToExtFS).
    #[arg(long = "dump-deref", value_parser = parse_deref)]
    derefs: Vec<(u32, i32, usize)>,

    /// Octets relevés à l'adresse contenue dans A0
    #[arg(long, default_value_t = 64)]
    break_dump: usize,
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
    let insert_floppy = |path: &Path| -> Result<()> {
        cmd.send(EmulatorCommand::InsertFloppy(0, path.to_string_lossy().into_owned(), true))?;
        println!("disquette insérée : {}", path.display());
        Ok(())
    };
    let mut floppy_pending = args.floppy.clone();
    if args.floppy_after.is_none()
        && let Some(path) = floppy_pending.take()
    {
        insert_floppy(&path)?;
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

    let breakpoints: Vec<Breakpoint> = args
        .breaks
        .iter()
        .map(|a| Breakpoint::Execution(*a))
        .chain(args.watches.iter().map(|a| Breakpoint::Bus(BusBreakpoint::ReadWrite, *a)))
        .collect();
    for bp in &breakpoints {
        cmd.send(EmulatorCommand::ToggleBreakpoint(*bp))?;
    }
    let mut break_log = match breakpoints.is_empty() {
        true => None,
        false => Some(File::create(args.work_dir.join("arrets.log"))?),
    };
    let mut hits = 0usize;
    let mut pending: Option<PendingHit> = None;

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
                EmulatorEvent::NextCode((addr, bytes)) => {
                    if let Some(p) = pending.as_mut() {
                        p.receive(addr, bytes);
                    }
                }
                EmulatorEvent::UserMessage(kind, msg) => eprintln!("snow ({kind:?}) : {msg}"),
                _ => (),
            }
        }

        if start.elapsed() >= deadline {
            break if args.until.is_some() { Outcome::Timeout } else { Outcome::Limit };
        }
        if let Some(text) = &args.floppy_after
            && floppy_pending.is_some()
            && contains(&modem_text, text.as_bytes())
        {
            insert_floppy(&floppy_pending.take().unwrap())?;
        }

        // Point d'arrêt traceur : relever, lire la mémoire, puis reprendre.
        if let Some(p) = &pending
            && p.complete()
        {
            let p = pending.take().unwrap();
            if let Some(log) = break_log.as_mut() {
                p.write(log)?;
            }
            if hits >= args.break_max {
                for bp in &breakpoints {
                    cmd.send(EmulatorCommand::ToggleBreakpoint(*bp))?;
                }
            }
            cmd.send(EmulatorCommand::Run)?;
            continue;
        }
        if stopped
            && pending.is_none()
            && hits < args.break_max
            && !breakpoints.is_empty()
            && let Some(status) = &last_status
        {
            hits += 1;
            let p = PendingHit::new(&status.regs, status.cycles, args.break_dump);
            cmd.send(EmulatorCommand::Disassemble(p.a0, args.break_dump))?;
            cmd.send(EmulatorCommand::Disassemble(p.sp, STACK_DUMP))?;
            pending = Some(p);
            continue;
        }
        if pending.is_some() {
            continue;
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
    for (addr, len) in &args.dumps {
        let bytes = read_memory(&mut emulator, &cmd, &events, *addr, *len)?;
        let path = args.work_dir.join(format!("memoire-{addr:06X}.bin"));
        fs::write(&path, &bytes)?;
        println!("mémoire : {} octets à ${addr:06X} dans {}", bytes.len(), path.display());
    }
    for (addr, off, len) in &args.derefs {
        let p = be32(&read_memory(&mut emulator, &cmd, &events, *addr, 4)?) & 0x00FF_FFFF;
        let q = be32(&read_memory(&mut emulator, &cmd, &events, p.wrapping_add(*off as u32), 4)?)
            & 0x00FF_FFFF;
        let bytes = read_memory(&mut emulator, &cmd, &events, q, *len)?;
        let path = args.work_dir.join(format!("memoire-deref-{addr:06X}.bin"));
        fs::write(&path, &bytes)?;
        println!("mémoire : ${addr:06X} → ${p:06X} → ${q:06X}, {} octets dans {}", bytes.len(), path.display());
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

/// Octets relevés au sommet de la pile à chaque arrêt (adresse de retour comprise).
const STACK_DUMP: usize = 16;

/// Arrêt en cours de relevé : registres connus, mémoire demandée à l'émulateur.
struct PendingHit {
    line: String,
    a0: u32,
    sp: u32,
    a0_bytes: Option<Vec<u8>>,
    sp_bytes: Option<Vec<u8>>,
    a0_len: usize,
}

impl PendingHit {
    fn new(r: &snow_core::cpu_m68k::regs::RegisterFile, cycles: Ticks, a0_len: usize) -> Self {
        // En mode superviseur, A7 est la pile superviseur (isp) ; sinon usp.
        let sp = if r.sr.supervisor() { r.isp } else { r.usp };
        Self {
            line: format!(
                "{cycles:>12} PC {:08X} SR {:04X} D0 {:08X} D1 {:08X} D2 {:08X} A0 {:08X} A1 {:08X} A2 {:08X} A7 {sp:08X}",
                r.pc, r.sr.sr(), r.d[0], r.d[1], r.d[2], r.a[0], r.a[1], r.a[2]
            ),
            a0: r.a[0],
            sp,
            a0_bytes: None,
            sp_bytes: None,
            a0_len,
        }
    }

    fn receive(&mut self, addr: u32, bytes: Vec<u8>) {
        // L'émulateur envoie aussi le code au PC à chaque statut : filtrer par adresse et taille.
        // Une adresse non lisible renvoie moins d'octets : seule l'adresse fait foi.
        if addr == self.a0 && self.a0_bytes.is_none() && bytes.len() <= self.a0_len {
            self.a0_bytes = Some(bytes);
        } else if addr == self.sp && self.sp_bytes.is_none() && bytes.len() <= STACK_DUMP {
            self.sp_bytes = Some(bytes);
        }
    }

    fn complete(&self) -> bool {
        self.a0_bytes.is_some() && self.sp_bytes.is_some()
    }

    fn write(&self, out: &mut File) -> Result<()> {
        let hex = |b: &Option<Vec<u8>>| {
            b.as_deref().unwrap_or_default().iter().map(|x| format!("{x:02X}")).collect::<String>()
        };
        writeln!(out, "{} | (A0) {} | (A7) {}", self.line, hex(&self.a0_bytes), hex(&self.sp_bytes))?;
        Ok(())
    }
}

fn parse_deref(s: &str) -> Result<(u32, i32, usize), String> {
    let parts: Vec<&str> = s.split(',').collect();
    let [a, o, l] = parts.as_slice() else {
        return Err("format attendu : ADRESSE,DÉCALAGE,LONGUEUR".into());
    };
    let off = match o.strip_prefix('-') {
        Some(v) => -(parse_addr(v)? as i32),
        None => parse_addr(o)? as i32,
    };
    Ok((parse_addr(a)?, off, parse_addr(l)? as usize))
}

/// Lit la mémoire émulée par la commande de désassemblage, qui renvoie les octets.
fn read_memory(
    emulator: &mut Emulator,
    cmd: &snow_core::emulator::comm::EmulatorCommandSender,
    events: &snow_core::emulator::comm::EmulatorEventReceiver,
    addr: u32,
    len: usize,
) -> Result<Vec<u8>> {
    cmd.send(EmulatorCommand::Disassemble(addr, len))?;
    loop {
        emulator.tick(1, ())?;
        if let Some(EmulatorEvent::NextCode((_, b))) = events
            .try_iter()
            .find(|e| matches!(e, EmulatorEvent::NextCode((a, _)) if *a == addr))
        {
            return Ok(b);
        }
    }
}

fn be32(b: &[u8]) -> u32 {
    u32::from_be_bytes([b[0], b[1], b[2], b[3]])
}

fn parse_range(s: &str) -> Result<(u32, usize), String> {
    let (a, l) = s.split_once(',').ok_or("format attendu : ADRESSE,LONGUEUR")?;
    Ok((parse_addr(a)?, parse_addr(l)? as usize))
}

fn parse_addr(s: &str) -> Result<u32, String> {
    let s = s.trim_start_matches('$').trim_start_matches("0x");
    u32::from_str_radix(s, 16).map_err(|_| format!("adresse hexadécimale invalide : {s}"))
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
