mod focus;
use std::{
    ffi::{c_char, c_void, CStr, CString},
    io::Read,
    path::Path,
    sync::{
        mpsc::{channel, Sender},
        OnceLock,
    },
    time::Instant,
};
use tinyasr::{Event, Files, Models, Options, Session};
enum Input {
    Start(bool, bool),
    Samples(Vec<f32>),
    End,
}
static IN: OnceLock<Sender<Input>> = OnceLock::new();
fn send(m: Input) {
    if let Some(tx) = IN.get() {
        let _ = tx.send(m);
    }
}
fn load(root: &Path) -> Result<Models, String> {
    let unpack = |name: &str| -> Result<Vec<u8>, String> {
        let mut data = vec![];
        let f = std::fs::File::open(root.join(name)).map_err(|e| e.to_string())?;
        flate2::read::GzDecoder::new(f)
            .read_to_end(&mut data)
            .map_err(|e| e.to_string())?;
        Ok(data)
    };
    let mut model = Models::load(Files {
        asr: &unpack("en-ru-uk.tzf.gz")?,
        vad: &unpack("silero_vad.onnx.gz")?,
    })?;
    model.set_para(Some(&unpack("tinypar.tpar.gz")?))?;
    model.set_threads(2);
    Ok(model)
}
type Callback = extern "C" fn(i32, *const c_char);
#[no_mangle]
pub unsafe extern "C" fn initialize(path: *const c_char, callback: Callback) {
    let root = CStr::from_ptr(path).to_string_lossy().into_owned();
    let (tx, rx) = channel();
    if IN.set(tx).is_err() {
        return;
    }
    std::thread::spawn(move || {
        let report =
            |code, text: &str| callback(code, CString::new(text).unwrap_or_default().as_ptr());
        let t = Instant::now();
        let model = match load(Path::new(&root)) {
            Ok(m) => m,
            Err(e) => {
                report(-1, &e);
                return;
            }
        };
        report(0, &format!("{} ms", t.elapsed().as_millis()));
        let mut session = None;
        let mut filter = None;
        let mut text = String::new();
        let mut last = String::new();
        for m in rx {
            let end = matches!(m, Input::End);
            let events = match m {
                Input::Start(en, enabled) => {
                    filter = enabled.then(focus::Focus::new);
                    text.clear();
                    last.clear();
                    let start = Instant::now();
                    let opt = Options {
                        clock: Some(Box::new(move || start.elapsed().as_secs_f64())),
                        beam: 1,
                        low_cpu: true,
                        ..Default::default()
                    };
                    match Session::new(&model, if en { "en" } else { "ru" }, opt) {
                        Ok(s) => session = Some(s),
                        Err(e) => {
                            report(-1, &e);
                            return;
                        }
                    }
                    continue;
                }
                Input::Samples(x) => match session.as_mut() {
                    Some(s) => {
                        let audio = match filter.as_mut() {
                            Some(f) => f.push(&x),
                            None => x,
                        };
                        if audio.is_empty() {
                            continue;
                        }
                        meter_update(&audio);
                        s.push(&audio)
                    }
                    None => continue,
                },
                Input::End => match session.take() {
                    Some(mut s) => {
                        let mut events = vec![];
                        if let Some(f) = filter.take() {
                            let tail = f.finish();
                            if !tail.is_empty() {
                                events.extend(s.push(&tail));
                            }
                        }
                        events.extend(s.finish());
                        events
                    }
                    None => continue,
                },
            };
            let mut draft = None;
            let mut changed = false;
            for e in events {
                let words = match e {
                    Event::Partial { open, tail } => {
                        let mut preview = text.clone();
                        append(&mut preview, open.into_iter().chain(tail));
                        draft = Some(preview);
                        continue;
                    }
                    Event::Commit(ws) => ws,
                    Event::Replace(ws) => {
                        text.clear();
                        ws
                    }
                    _ => continue,
                };
                changed = true;
                draft = None;
                append(&mut text, words);
            }
            if !end && (changed || draft.is_some()) {
                let current = draft.as_ref().unwrap_or(&text);
                if !current.is_empty() && *current != last {
                    report(2, current);
                    last.clone_from(current);
                }
            }
            if end {
                report(1, text.trim());
                text.clear()
            }
        }
    });
}
#[no_mangle]
pub extern "C" fn begin_session(en: bool, enabled: bool) {
    LEVEL.store(0, Ordering::Relaxed);
    send(Input::Start(en, enabled))
}
#[no_mangle]
pub extern "C" fn end_session() {
    send(Input::End)
}
#[no_mangle]
pub unsafe extern "C" fn samples(p: *const f32, n: usize) {
    if n > 0 {
        let pcm = std::slice::from_raw_parts(p, n);
        send(Input::Samples(pcm.to_vec()))
    }
}

// Main-thread hotkey state. Ignore key repeats and never start on release.
#[derive(Default)]
struct Key {
    down: bool,
}
impl Key {
    fn edge(&mut self, down: bool, toggle: bool, recording: bool) -> i32 {
        if self.down == down {
            return 0;
        }
        self.down = down;
        match (down, toggle, recording) {
            (true, _, false) => 1,
            (false, false, true) | (true, true, true) => -1,
            _ => 0,
        }
    }
}
thread_local! {static KEY:std::cell::RefCell<Key>=Default::default();}
#[no_mangle]
pub extern "C" fn edge(down: bool, toggle: bool, recording: bool) -> i32 {
    KEY.with(|k| k.borrow_mut().edge(down, toggle, recording))
}

type Ptr = *mut c_void;
#[repr(C)]
struct Format {
    rate: f64,
    id: u32,
    flags: u32,
    packet: u32,
    frames: u32,
    frame: u32,
    channels: u32,
    bits: u32,
    reserved: u32,
}
#[repr(C)]
struct Buffer {
    capacity: u32,
    data: *mut f32,
    size: u32,
}
#[link(name = "AudioToolbox", kind = "framework")]
extern "C" {
    fn AudioQueueNewInput(
        format: *const Format,
        cb: extern "C" fn(Ptr, Ptr, *mut Buffer, Ptr, u32, Ptr),
        data: Ptr,
        runloop: Ptr,
        mode: Ptr,
        flags: u32,
        q: *mut Ptr,
    ) -> i32;
    fn AudioQueueAllocateBuffer(q: Ptr, size: u32, b: *mut *mut Buffer) -> i32;
    fn AudioQueueEnqueueBuffer(q: Ptr, b: *mut Buffer, n: u32, d: Ptr) -> i32;
    fn AudioQueueStart(q: Ptr, t: Ptr) -> i32;
    fn AudioQueueStop(q: Ptr, now: u8) -> i32;
    fn AudioQueueDispose(q: Ptr, now: u8) -> i32;
}
use std::ptr::null_mut as nil;
extern "C" fn capture(_: Ptr, q: Ptr, b: *mut Buffer, _: Ptr, _: u32, _: Ptr) {
    unsafe {
        samples((*b).data, (*b).size as usize / 4);
        AudioQueueEnqueueBuffer(q, b, 0, nil());
    }
}
#[no_mangle]
pub unsafe extern "C" fn microphone() -> Ptr {
    let fmt = Format {
        rate: 16000.,
        id: u32::from_be_bytes(*b"lpcm"),
        flags: 9,
        packet: 4,
        frames: 1,
        frame: 4,
        channels: 1,
        bits: 32,
        reserved: 0,
    };
    let mut q = nil();
    if AudioQueueNewInput(&fmt, capture, nil(), nil(), nil(), 0, &mut q) != 0 {
        return nil();
    }
    for _ in 0..4 {
        let mut b = nil();
        if AudioQueueAllocateBuffer(q, 2560, &mut b) != 0
            || AudioQueueEnqueueBuffer(q, b, 0, nil()) != 0
        {
            AudioQueueDispose(q, 1);
            return nil();
        }
    }
    if AudioQueueStart(q, nil()) != 0 {
        AudioQueueDispose(q, 1);
        return nil();
    }
    q
}
#[no_mangle]
pub unsafe extern "C" fn close_microphone(q: Ptr) {
    if !q.is_null() {
        AudioQueueStop(q, 1);
        AudioQueueDispose(q, 1);
    }
}
#[test]
fn modes() {
    for toggle in [true, false] {
        let mut key = Key::default();
        assert_eq!(key.edge(true, toggle, false), 1);
        assert_eq!(key.edge(true, toggle, true), 0);
        assert_eq!(key.edge(false, toggle, true), if toggle { 0 } else { -1 });
        if toggle {
            assert_eq!(key.edge(true, true, true), -1);
            assert_eq!(key.edge(false, true, false), 0)
        }
    }
}

fn append(text: &mut String, words: impl IntoIterator<Item = tinyasr::Word>) {
    for w in words {
        if !w.join && !text.is_empty() && !w.text.starts_with('\n') && !text.ends_with('\n') {
            text.push(' ')
        }
        text.push_str(&w.text)
    }
}

use std::sync::atomic::{AtomicU32, Ordering};
static LEVEL: AtomicU32 = AtomicU32::new(0);
#[no_mangle]
pub extern "C" fn speech_level() -> f32 {
    LEVEL.load(Ordering::Relaxed) as f32 / 1000.
}
#[test]
fn meter() {
    let quiet = [0f32; 640];
    let voice = [0.06f32; 640];
    {
        meter_update(&quiet);
        assert_eq!(speech_level(), 0.);
        meter_update(&voice);
        assert!(speech_level() > 0.6);
    }
}

fn meter_update(pcm: &[f32]) {
    let rms = (pcm.iter().map(|x| x * x).sum::<f32>() / pcm.len() as f32).sqrt();
    LEVEL.store(
        ((rms * 9.).sqrt().min(1.) * 1000.) as u32,
        Ordering::Relaxed,
    );
}
