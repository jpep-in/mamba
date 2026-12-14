// Copyright (C) 2026  Jonathan Pepin
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Exécutant sans fenêtre de Snow (snow_core, révision 85608d8) pour les essais Mamba.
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
use snow_core::cpu_m68k::bus::InspectView;
use snow_core::cpu_m68k::cpu::{Breakpoint, BusBreakpoint, SystrapHistoryEntry};
use snow_core::devices::{
    DeviceConfig, DeviceModel, DisplayConfig, EthernetConfig, EthernetLinkType, FunctionConfig,
    HardDiskConfig, built_in, bus_id,
};
use snow_core::emulator::{Emulator, MachineConfig};
use snow_core::keymap::{KeyEvent, Keymap};
use snow_core::emulator::comm::{
    EmulatorCommand, EmulatorCommandSender, EmulatorEvent, EmulatorSpeed, EmulatorStatus,
};
use snow_core::mac::MacModel;
use snow_core::mac::scc::SccCh;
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

    /// Mémoire vive en Ko, parmi celles que le modèle admet (1024, 2048 ou 4096
    /// pour un Plus) ; à défaut, celle du modèle
    #[arg(long)]
    ram: Option<usize>,

    /// Fichier de PRAM conservé d'un essai à l'autre (créé s'il manque) :
    /// AppleTalk actif, réglages du Chooser et des tableaux de bord
    #[arg(long)]
    pram: Option<PathBuf>,

    /// ROM vidéo de la SE/30, exigée par Snow pour ce modèle
    #[arg(long = "video-rom")]
    video_rom: Option<PathBuf>,

    /// Disque SCSI « ID=image » ; l'image est copiée dans --work-dir
    #[arg(long = "hdd", value_parser = parse_hdd)]
    hdds: Vec<(usize, PathBuf)>,

    /// Dossier des copies de travail et des produits
    #[arg(long)]
    work_dir: PathBuf,

    /// Disquette insérée dans le drive interne (lecture seule)
    #[arg(long)]
    floppy: Option<PathBuf>,

    /// N'insérer la disquette qu'après ce texte sur le port modem ; sinon dès le
    /// départ, où la ROM tente d'y démarrer et éjecte un disque illisible
    #[arg(long, requires = "floppy")]
    floppy_after: Option<String>,

    /// Carte DaynaPORT en NAT à cet ID SCSI
    #[arg(long)]
    ethernet: Option<usize>,

    /// Carte Apple Ethernet LC Twisted-Pair en NAT dans le slot PDS d'un LC,
    /// LC II, LC III ou LC 475 ; sa ROM, sans driver, est construite par Snow
    #[arg(long, conflicts_with = "ethernet")]
    pds_ethernet: bool,

    /// Capture pcap du trafic de la carte DaynaPORT
    #[arg(long, requires = "ethernet")]
    pcap: Option<PathBuf>,

    /// Link the DaynaPORT card to this existing Linux tap interface instead
    /// of the NAT (EtherTalk and multicast pass; build with --features tap)
    #[cfg(feature = "tap")]
    #[arg(long, requires = "ethernet")]
    tap: Option<String>,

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

    /// Nombre d'arrêts relevés avant de retirer les breakpoints
    #[arg(long, default_value_t = 200)]
    break_max: usize,

    /// Vidage mémoire en fin d'exécution, « ADRESSE,LONGUEUR » en hexadécimal ;
    /// écrit memoire-ADRESSE.bin dans --work-dir
    #[arg(long = "dump", value_parser = parse_range)]
    dumps: Vec<(u32, usize)>,

    /// Vidage indirect « ADRESSE,DÉCALAGE,LONGUEUR » : p = long en ADRESSE,
    /// q = long en p + DÉCALAGE (signé), puis LONGUEUR octets en q ; écrit
    /// memoire-deref-ADRESSE.bin. Sert à lire le journal de MambaTrace
    /// (« 3F2,-4,LONGUEUR » : pointeur rangé juste avant le hook ToExtFS).
    #[arg(long = "dump-deref", value_parser = parse_deref)]
    derefs: Vec<(u32, i32, usize)>,

    /// Clic de souris « X,Y,MS » : position en pixels, instant en millisecondes
    /// de temps émulé depuis la mise sous tension (répétable)
    #[arg(long = "click", value_parser = parse_click)]
    clicks: Vec<(u16, u16, u64)>,

    /// Double-clic « X,Y,MS » (répétable)
    #[arg(long = "double-click", value_parser = parse_click)]
    double_clicks: Vec<(u16, u16, u64)>,

    /// Glisser « X1,Y1,X2,Y2,MS » : appui en X1,Y1, déplacement en 40 pas
    /// de 15 ms, relâchement en X2,Y2 (copie ou déplacement dans le Finder)
    #[arg(long = "drag", value_parser = parse_drag)]
    drags: Vec<(u16, u16, u16, u16, u64)>,

    /// Frappe « MS,SÉQUENCE » à cet instant (ms émulées) : lettres, chiffres,
    /// espace, ponctuation simple, et jetons {return} {tab} {delete} {cmd-X}
    /// (répétable). Exemple : « 20000,Mamba{cmd-o} »
    #[arg(long = "keys", value_parser = parse_keys)]
    keys: Vec<(u64, String)>,

    /// Capture d'écran intermédiaire à cet instant (ms émulées), écrite dans
    /// ecran-MS.png du dossier de travail (répétable)
    #[arg(long = "screenshot-at")]
    screenshots_at: Vec<u64>,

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
    // Warn par défaut ; RUST_LOG (par exemple snow_core::mac::scsi=debug) prime.
    env_logger::Builder::new()
        .filter_level(log::LevelFilter::Warn)
        .parse_default_env()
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

    let ram = match args.ram {
        Some(kb) if model.ram_size_options().contains(&(kb * 1024)) => Some(kb * 1024),
        Some(kb) => bail!(
            "{kb} Ko de mémoire : le modèle {model:?} admet {:?} Ko",
            model.ram_size_options().iter().map(|b| b / 1024).collect::<Vec<_>>()
        ),
        None => None,
    };
    let mut machine = MachineConfig::new(&rom, model);
    machine.ram_size = ram;

    // Périphériques : disques SCSI, carte DaynaPORT, vidéo de la SE/30. Snow
    // complète la liste par ceux que le modèle a d'office (lecteurs, vidéo).
    let mut devices = Vec::new();
    // Snow écrit dans l'image par mmap : jamais d'image d'origine attachée.
    for (id, image) in &args.hdds {
        let copy = args.work_dir.join(format!("scsi{id}.img"));
        fs::copy(image, &copy).with_context(|| format!("copie de {}", image.display()))?;
        println!("scsi{id} : {} (copie de {})", copy.display(), image.display());
        devices.push(device(
            bus_id::SCSI,
            &id.to_string(),
            DeviceModel::ScsiHardDisk,
            None,
            FunctionConfig::HardDisk(HardDiskConfig { media: Some(copy) }),
        ));
    }
    if let Some(id) = args.ethernet {
        #[cfg(feature = "tap")]
        let link = match &args.tap {
            Some(name) => EthernetLinkType::TapBridge(name.clone()),
            None => EthernetLinkType::NAT,
        };
        #[cfg(not(feature = "tap"))]
        let link = EthernetLinkType::NAT;
        devices.push(device(
            bus_id::SCSI,
            &id.to_string(),
            DeviceModel::DaynaPortScsiLink,
            None,
            FunctionConfig::Ethernet(EthernetConfig { mac: None, link }),
        ));
    }
    if args.pds_ethernet {
        devices.push(device(
            bus_id::PDS_LC,
            "0",
            DeviceModel::AppleEthernetLcTp,
            None,
            FunctionConfig::Ethernet(EthernetConfig { mac: None, link: EthernetLinkType::NAT }),
        ));
    }
    if let Some(p) = &args.video_rom {
        devices.push(device(
            bus_id::BUILT_IN,
            built_in::VIDEO,
            DeviceModel::SE30Video,
            Some(p.clone()),
            FunctionConfig::Display(DisplayConfig { monitor: None, vram_size: None }),
        ));
    }
    let (mut emulator, displays, refused) = Emulator::new(&machine, devices)?;
    if let Some(r) = refused.first() {
        bail!("périphérique refusé, {} {} : {}", r.config.bus, r.config.slot, r.reason);
    }
    // Le premier écran : le seul des modèles essayés.
    let frame_recv = displays.first().context("aucun écran")?.receiver.clone();
    if let Some(p) = &args.pram {
        emulator.persist_pram(p);
    }
    let cmd = emulator.create_cmd_sender();
    let events = emulator.create_event_recv();

    let insert_floppy = |path: &Path| -> Result<()> {
        // Drive interne : emplacement « 1 » du bus SWIM.
        cmd.send(EmulatorCommand::LoadMedia(bus_id::SWIM.into(), "1".into(), path.to_path_buf(), true))?;
        println!("disquette insérée : {}", path.display());
        Ok(())
    };
    let mut floppy_pending = args.floppy.clone();
    if args.floppy_after.is_none()
        && let Some(path) = floppy_pending.take()
    {
        insert_floppy(&path)?;
    }
    if let (Some(id), Some(pcap)) = (args.ethernet, &args.pcap) {
        cmd.send(EmulatorCommand::EthernetStartCapture(bus_id::SCSI.into(), id.to_string(), pcap.clone()))?;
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
    let mut last_frame: Option<Frame> = None;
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
    // Fichier de passage des lectures de mémoire (MemoryExport).
    let scratch = args.work_dir.join("lecture-memoire.bin");
    let cpm = cycles_per_ms(model);
    let mut mouse = mouse_schedule(&args, cpm);
    let mut shots: Vec<u64> = args.screenshots_at.clone();
    shots.sort_unstable_by(|a, b| b.cmp(a));

    let outcome = loop {
        emulator.tick(1, ())?;
        if let Some(buf) = frame_recv.lock().unwrap().take() {
            last_frame = Some(Frame::from(buf));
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

        if start.elapsed() >= deadline {
            break if args.until.is_some() { Outcome::Timeout } else { Outcome::Limit };
        }
        while mouse.last().is_some_and(|(c, _)| *c <= emulator.get_cycles()) {
            cmd.send(mouse.pop().unwrap().1)?;
        }
        if let Some(ms) = shots.last().copied()
            && ms * cpm <= emulator.get_cycles()
            && let Some(frame) = &last_frame
        {
            shots.pop();
            write_png(&args.work_dir.join(format!("ecran-{ms}.png")), frame)?;
        }
        if let Some(text) = &args.floppy_after
            && floppy_pending.is_some()
            && contains(&modem_text, text.as_bytes())
        {
            insert_floppy(&floppy_pending.take().unwrap())?;
        }

        // Point d'arrêt traceur : relever registres et mémoire, puis reprendre.
        if stopped
            && hits < args.break_max
            && !breakpoints.is_empty()
            && let Some(status) = &last_status
        {
            hits += 1;
            let mut hit = BreakHit::new(&status.regs, status.cycles);
            hit.a0_bytes = read_memory(&mut emulator, &cmd, &scratch, hit.a0, args.break_dump)?;
            hit.sp_bytes = read_memory(&mut emulator, &cmd, &scratch, hit.sp, STACK_DUMP)?;
            if let Some(log) = break_log.as_mut() {
                hit.write(log)?;
            }
            if hits >= args.break_max {
                for bp in &breakpoints {
                    cmd.send(EmulatorCommand::ToggleBreakpoint(*bp))?;
                }
            }
            cmd.send(EmulatorCommand::Run)?;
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
    if let (Some(path), Some(frame)) = (&args.screenshot, &last_frame) {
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
        let bytes = read_memory(&mut emulator, &cmd, &scratch, *addr, *len)?;
        let path = args.work_dir.join(format!("memoire-{addr:06X}.bin"));
        fs::write(&path, &bytes)?;
        println!("mémoire : {} octets à ${addr:06X} dans {}", bytes.len(), path.display());
    }
    for (addr, off, len) in &args.derefs {
        let p = be32(&read_memory(&mut emulator, &cmd, &scratch, *addr, 4)?) & 0x00FF_FFFF;
        let at = p.wrapping_add(*off as u32) & 0x00FF_FFFF;
        let q = be32(&read_memory(&mut emulator, &cmd, &scratch, at, 4)?) & 0x00FF_FFFF;
        if q == 0 {
            // Pointeur nul, ou hors de la mémoire lisible, que Snow rend en zéros :
            // par exemple ToExtFS rendu à $FFFFFFFF.
            println!("mémoire : ${addr:06X} → ${p:06X}, ${at:06X} nul ou illisible : rien d'écrit");
            continue;
        }
        let bytes = read_memory(&mut emulator, &cmd, &scratch, q, *len)?;
        let path = args.work_dir.join(format!("memoire-deref-{addr:06X}.bin"));
        fs::write(&path, &bytes)?;
        println!("mémoire : ${addr:06X} → ${p:06X} → ${q:06X}, {} octets dans {}", bytes.len(), path.display());
    }
    if let (Some(id), Some(_)) = (args.ethernet, &args.pcap) {
        cmd.send(EmulatorCommand::EthernetStopCapture(bus_id::SCSI.into(), id.to_string()))?;
        emulator.tick(1, ())?;
    }
    let _ = fs::remove_file(&scratch);
    if outcome == Outcome::Stopped {
        bail_if_breakpoint(&last_status)?;
    }
    Ok(outcome)
}

/// Octets relevés au sommet de la pile à chaque arrêt (adresse de retour comprise).
const STACK_DUMP: usize = 16;

/// Arrêt relevé : registres, octets pointés par A0 et sommet de pile.
struct BreakHit {
    line: String,
    a0: u32,
    sp: u32,
    a0_bytes: Vec<u8>,
    sp_bytes: Vec<u8>,
}

impl BreakHit {
    fn new(r: &snow_core::cpu_m68k::regs::RegisterFile, cycles: Ticks) -> Self {
        // En mode superviseur, A7 est la pile superviseur (isp) ; sinon usp.
        let sp = if r.sr.supervisor() { r.isp } else { r.usp };
        Self {
            line: format!(
                "{cycles:>12} PC {:08X} SR {:04X} D0 {:08X} D1 {:08X} D2 {:08X} A0 {:08X} A1 {:08X} A2 {:08X} A7 {sp:08X}",
                r.pc, r.sr.sr(), r.d[0], r.d[1], r.d[2], r.a[0], r.a[1], r.a[2]
            ),
            a0: r.a[0],
            sp,
            a0_bytes: Vec::new(),
            sp_bytes: Vec::new(),
        }
    }

    fn write(&self, out: &mut File) -> Result<()> {
        let hex = |b: &[u8]| b.iter().map(|x| format!("{x:02X}")).collect::<String>();
        writeln!(out, "{} | (A0) {} | (A7) {}", self.line, hex(&self.a0_bytes), hex(&self.sp_bytes))?;
        Ok(())
    }
}

fn parse_drag(s: &str) -> Result<(u16, u16, u16, u16, u64), String> {
    let parts: Vec<&str> = s.split(',').collect();
    let [x1, y1, x2, y2, ms] = parts.as_slice() else {
        return Err("format attendu : X1,Y1,X2,Y2,MS".into());
    };
    let num = |v: &str| v.trim().parse::<u64>().map_err(|_| format!("nombre invalide : {v}"));
    Ok((num(x1)? as u16, num(y1)? as u16, num(x2)? as u16, num(y2)? as u16, num(ms)?))
}

fn parse_click(s: &str) -> Result<(u16, u16, u64), String> {
    let parts: Vec<&str> = s.split(',').collect();
    let [x, y, ms] = parts.as_slice() else {
        return Err("format attendu : X,Y,MS".into());
    };
    let num = |v: &str| v.trim().parse::<u64>().map_err(|_| format!("nombre invalide : {v}"));
    Ok((num(x)? as u16, num(y)? as u16, num(ms)?))
}

/// Cycles CPU par milliseconde, fréquence du bus de Snow : 7,8336 MHz pour les
/// compacts à 68000, 15,6672 MHz pour la famille Mac II, la SE/30, le LC et le
/// LC II, 25 MHz pour le LC III, le LC 475 et le Quadra 700, 33,3 MHz pour le
/// Quadra 800. Les instants de --click, --keys et --screenshot-at sont des
/// millisecondes émulées.
fn cycles_per_ms(model: MacModel) -> u64 {
    match model {
        MacModel::MacII | MacModel::MacIIFDHD | MacModel::MacIIx | MacModel::MacIIcx
        | MacModel::SE30 | MacModel::LC | MacModel::LCII => 15667,
        MacModel::LCIII | MacModel::LC475 | MacModel::Quadra700 => 25000,
        MacModel::Quadra800 => 33333,
        _ => 7834,
    }
}

/// Actions de souris programmées : cycle, commande.
fn mouse_schedule(args: &Args, cpm: u64) -> Vec<(Ticks, EmulatorCommand)> {
    let mut plan = Vec::new();
    let press = |plan: &mut Vec<(Ticks, EmulatorCommand)>, x: u16, y: u16, ms: u64, times: u64| {
        let base = ms * cpm;
        plan.push((base, EmulatorCommand::MouseUpdateAbsolute { x, y, display: 0 }));
        for k in 0..times {
            // 20 ms avant l'appui, 60 ms d'appui, 80 ms entre deux clics.
            let down = base + (20 + k * 140) * cpm;
            let btn = |b| EmulatorCommand::MouseUpdateRelative { relx: 0, rely: 0, btn: Some(b) };
            plan.push((down, btn(true)));
            plan.push((down + 60 * cpm, btn(false)));
        }
    };
    for (x, y, ms) in &args.clicks {
        press(&mut plan, *x, *y, *ms, 1);
    }
    for (x, y, ms) in &args.double_clicks {
        press(&mut plan, *x, *y, *ms, 2);
    }
    let btn = |b| EmulatorCommand::MouseUpdateRelative { relx: 0, rely: 0, btn: Some(b) };
    for (x1, y1, x2, y2, ms) in &args.drags {
        let base = ms * cpm;
        plan.push((base, EmulatorCommand::MouseUpdateAbsolute { x: *x1, y: *y1, display: 0 }));
        plan.push((base + 50 * cpm, btn(true)));
        for k in 1..=40u64 {
            let lerp = |a: u16, b: u16| (a as i64 + (b as i64 - a as i64) * k as i64 / 40) as u16;
            plan.push((
                base + (100 + k * 15) * cpm,
                EmulatorCommand::MouseUpdateAbsolute { x: lerp(*x1, *x2), y: lerp(*y1, *y2), display: 0 },
            ));
        }
        plan.push((base + 800 * cpm, btn(false)));
    }
    // Frappes : appui 30 ms, une touche toutes les 80 ms ; ⌘ et majuscule
    // encadrent la touche.
    let key = |down: bool, code: u8| {
        EmulatorCommand::KeyEvent(if down {
            KeyEvent::KeyDown(code, Keymap::Universal)
        } else {
            KeyEvent::KeyUp(code, Keymap::Universal)
        })
    };
    for (ms, seq) in &args.keys {
        let strokes = key_strokes(seq).unwrap_or_default();
        for (i, (code, cmd, shift)) in strokes.into_iter().enumerate() {
            let t0 = (ms + i as u64 * 80) * cpm;
            let modifier = if cmd { Some(0x37) } else if shift { Some(0x38) } else { None };
            if let Some(m) = modifier {
                plan.push((t0, key(true, m)));
            }
            plan.push((t0 + 5 * cpm, key(true, code)));
            plan.push((t0 + 35 * cpm, key(false, code)));
            if let Some(m) = modifier {
                plan.push((t0 + 45 * cpm, key(false, m)));
            }
        }
    }
    plan.sort_by_key(|(c, _)| *c);
    plan.reverse(); // le prochain en fin de vecteur
    plan
}

fn parse_keys(s: &str) -> Result<(u64, String), String> {
    let (ms, seq) = s.split_once(',').ok_or("format attendu : MS,SÉQUENCE")?;
    let ms = ms.trim().parse::<u64>().map_err(|_| format!("instant invalide : {ms}"))?;
    key_strokes(seq)?;
    Ok((ms, seq.to_string()))
}

/// Code de touche virtuel Macintosh (clavier « universel » de Snow) et majuscule.
fn key_code(c: char) -> Option<(u8, bool)> {
    const LOWER: &str = "asdfhgzxcv\0bqweryt123465=97-80]ou[ip\0lj'k;\\,/nm.";
    // Shifted punctuation of the US layout: typed as the key below it.
    const SHIFTED: &str = "!@#$%^&*()_+{}|:\"<>?";
    const BASE: &str = "1234567890-=[]\\;',./";
    if let Some(i) = SHIFTED.find(c) {
        let base = BASE.chars().nth(i)?;
        let code = LOWER.chars().position(|k| k == base)?;
        return Some((code as u8, true));
    }
    let lower = c.to_ascii_lowercase();
    let code = LOWER.chars().position(|k| k == lower && k != '\0')?;
    Some((code as u8, c.is_ascii_uppercase()))
}

/// Frappes d'une séquence : (code, avec ⌘, avec majuscule).
fn key_strokes(seq: &str) -> Result<Vec<(u8, bool, bool)>, String> {
    let mut out = Vec::new();
    let mut rest = seq;
    while let Some(c) = rest.chars().next() {
        if c == '{' {
            let end = rest.find('}').ok_or("jeton non fermé")?;
            let token = &rest[1..end];
            rest = &rest[end + 1..];
            match token {
                "return" => out.push((0x24, false, false)),
                "tab" => out.push((0x30, false, false)),
                "delete" => out.push((0x33, false, false)),
                _ => {
                    let k = token.strip_prefix("cmd-").ok_or(format!("jeton inconnu : {token}"))?;
                    let ch = k.chars().next().ok_or("jeton cmd- vide")?;
                    let (code, _) = key_code(ch).ok_or(format!("touche inconnue : {ch}"))?;
                    out.push((code, true, false));
                }
            }
        } else {
            rest = &rest[c.len_utf8()..];
            if c == ' ' {
                out.push((0x31, false, false));
            } else {
                let (code, shift) = key_code(c).ok_or(format!("touche inconnue : {c}"))?;
                out.push((code, false, shift));
            }
        }
    }
    Ok(out)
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

/// Lit la mémoire émulée, en adresses logiques comme le processeur : Snow
/// l'écrit dans un fichier pendant le tick qui suit la commande. Ce qu'il ne
/// peut pas lire y est rendu en zéros.
fn read_memory(
    emulator: &mut Emulator,
    cmd: &EmulatorCommandSender,
    scratch: &Path,
    addr: u32,
    len: usize,
) -> Result<Vec<u8>> {
    let _ = fs::remove_file(scratch);
    cmd.send(EmulatorCommand::MemoryExport {
        path: scratch.to_path_buf(),
        start: addr,
        len,
        view: InspectView::Virtual,
    })?;
    emulator.tick(1, ())?;
    let bytes = fs::read(scratch).with_context(|| format!("lecture de ${addr:06X}"))?;
    if bytes.len() != len {
        bail!("lecture de ${addr:06X} : {} octets sur {len}", bytes.len());
    }
    Ok(bytes)
}

/// Un périphérique de la liste donnée à Snow.
fn device(bus: &str, slot: &str, model: DeviceModel, rom: Option<PathBuf>, function: FunctionConfig) -> DeviceConfig {
    DeviceConfig { bus: bus.into(), slot: slot.into(), model: Some(model), rom, function }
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

/// Image d'écran RGBA conservée pour les captures.
struct Frame {
    width: u32,
    height: u32,
    rgba: Vec<u8>,
}

impl From<DisplayBuffer> for Frame {
    fn from(buf: DisplayBuffer) -> Self {
        Self { width: u32::from(buf.width()), height: u32::from(buf.height()), rgba: buf.into_inner() }
    }
}

fn write_png(path: &Path, frame: &Frame) -> Result<()> {
    let mut encoder = png::Encoder::new(File::create(path)?, frame.width, frame.height);
    encoder.set_color(png::ColorType::Rgba);
    encoder.set_depth(png::BitDepth::Eight);
    encoder.write_header()?.write_image_data(&frame.rgba)?;
    Ok(())
}

/// Un arrêt non demandé vient d'un breakpoint ou d'une erreur du cœur.
fn bail_if_breakpoint(status: &Option<Box<EmulatorStatus>>) -> Result<()> {
    if let Some(s) = status
        && !s.breakpoints.is_empty()
    {
        bail!("arrêt sur breakpoint à PC {:08X}", s.regs.pc);
    }
    Ok(())
}
