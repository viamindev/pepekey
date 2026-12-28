use super::samples;
use std::ffi::c_void;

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
