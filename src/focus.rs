// The existing mono capture and ASR run at 16 kHz. RNNoise consumes 10 ms
// of 48 kHz PCM and has one frame of algorithmic latency.
use nnnoiseless::DenoiseState;
const N: usize = 160;
pub struct Focus {
    net: Box<DenoiseState<'static>>,
    frame: [f32; N],
    prev: [f32; N],
    pos: usize,
    primed: bool,
    last: f32,
    speech: f32,
}
impl Focus {
    pub fn new() -> Self {
        Self {
            net: DenoiseState::new(),
            frame: [0.; N],
            prev: [0.; N],
            pos: 0,
            primed: false,
            last: 0.,
            speech: 0.,
        }
    }
    fn run(&mut self, out: &mut Vec<f32>) {
        let mut input = [0.; 480];
        let mut clean = [0.; 480];
        for (i, &x) in self.frame.iter().enumerate() {
            let v = x.clamp(-1., 1.) * 32767.;
            input[3 * i] = (2. * self.last + v) / 3.;
            input[3 * i + 1] = (self.last + 2. * v) / 3.;
            input[3 * i + 2] = v;
            self.last = v;
        }
        let prob = self.net.process_frame(&mut clean, &input).clamp(0., 1.);
        // Fast speech onset, slow release to protect trailing consonants.
        let prior = self.speech;
        self.speech = prob.max(prior * 0.94);
        if self.primed {
            for i in 0..N {
                // Keep a little time-aligned original signal for quiet consonants.
                let wet = clean[3 * i + 2] / 32768.;
                let v = prior + (self.speech - prior) * (i + 1) as f32 / N as f32;
                let dry = 0.07 + 0.25 * v;
                let gain = 0.50 + 0.50 * (v * 3.).min(1.);
                out.push((gain * ((1. - dry) * wet + dry * self.prev[i])).clamp(-1., 1.));
            }
        }
        self.prev = self.frame;
        self.primed = true;
        self.pos = 0;
    }
    pub fn push(&mut self, x: &[f32]) -> Vec<f32> {
        let mut out = Vec::with_capacity(x.len() + N);
        for &v in x {
            self.frame[self.pos] = v;
            self.pos += 1;
            if self.pos == N {
                self.run(&mut out);
            }
        }
        out
    }
    pub fn finish(mut self) -> Vec<f32> {
        let mut out = Vec::with_capacity(2 * N);
        let rest = self.pos;
        if rest > 0 {
            self.frame[rest..].fill(0.);
            self.run(&mut out);
        }
        self.frame.fill(0.);
        self.run(&mut out);
        if rest > 0 {
            out.truncate(out.len() - N + rest);
        }
        out
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    fn filter(x: &[f32], chunk: usize) -> Vec<f32> {
        let mut f = Focus::new();
        let mut y = vec![];
        for b in x.chunks(chunk) {
            y.extend(f.push(b));
        }
        y.extend(f.finish());
        y
    }
    #[test]
    fn boundaries() {
        for n in [0, 1, 159, 160, 161, 319, 320, 640, 1027] {
            let x = vec![0.0; n];
            assert_eq!(filter(&x, 137), x);
        }
    }
    #[test]
    fn background() {
        let mut seed = 123u32;
        let x: Vec<f32> = (0..48000)
            .map(|i| {
                seed = seed.wrapping_mul(1664525).wrapping_add(1013904223);
                0.035 * (i as f32 * std::f32::consts::TAU * 120. / 16000.).sin()
                    + 0.015 * (seed as i32 as f32 / 2147483648.)
            })
            .collect();
        let t = std::time::Instant::now();
        let y = filter(&x, 640);
        println!("3s audio processed in {:?}", t.elapsed());
        assert_eq!(y.len(), x.len());
        assert_eq!(y, filter(&x, 137));
        let power = |a: &[f32]| a[16000..].iter().map(|s| s * s).sum::<f32>();
        let db = 10. * (power(&x) / power(&y)).log10();
        println!("stationary noise reduction {:.1} dB", db);
        assert!(db > 6.);
    }
}
