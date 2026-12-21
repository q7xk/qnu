//! Pure text algorithms for the Rust coreutils (no syscalls, no alloc).
//! Designed to be host-testable: see the host harness in scripts/
//! docs (functions operate only on byte slices and fixed buffers).

/// Incremental wc-style statistics (lines, words, bytes).
#[derive(Copy, Clone, Default)]
pub struct Stats {
    pub lines: u64,
    pub words: u64,
    pub bytes: u64,
    in_word: bool,
}

impl Stats {
    pub fn push(&mut self, data: &[u8]) {
        for &b in data {
            self.bytes += 1;
            if b == b'\n' {
                self.lines += 1;
                self.in_word = false;
            } else if b == b' ' || b == b'\t' || b == b'\r' {
                self.in_word = false;
            } else if !self.in_word {
                self.words += 1;
                self.in_word = true;
            }
        }
    }
}

/// Naive substring search (fixed-string grep; no regex by design).
pub fn contains(haystack: &[u8], needle: &[u8]) -> bool {
    if needle.is_empty() {
        return true;
    }
    if needle.len() > haystack.len() {
        return false;
    }
    haystack.windows(needle.len()).any(|w| w == needle)
}

pub fn contains_ci(haystack: &[u8], needle: &[u8]) -> bool {
    if needle.is_empty() {
        return true;
    }
    if needle.len() > haystack.len() {
        return false;
    }
    haystack
        .windows(needle.len())
        .any(|w| w.iter().zip(needle.iter()).all(|(a, b)| lower(*a) == lower(*b)))
}

fn lower(b: u8) -> u8 {
    if b >= b'A' && b <= b'Z' {
        b + 32
    } else {
        b
    }
}

/// Extract 1-based field `field` from `line` split by single-byte
/// delimiter into `out`. If the field is absent the whole line is
/// copied (GNU cut pass-through). Returns bytes written.
pub fn cut_field(line: &[u8], delim: u8, field: usize, out: &mut [u8]) -> usize {
    let mut cur = 1usize;
    let mut start = 0usize;
    // Strip a trailing newline for field-splitting purposes; caller
    // re-adds it via the has_newline flag convention below.
    let mut end = line.len();
    let has_nl = end > 0 && line[end - 1] == b'\n';
    if has_nl {
        end -= 1;
    }
    let mut i = 0usize;
    while i <= end {
        if i == end || line[i] == delim {
            if cur == field {
                let seg = &line[start..i];
                let n = core::cmp::min(seg.len(), out.len());
                out[..n].copy_from_slice(&seg[..n]);
                let mut written = n;
                if has_nl && written < out.len() {
                    out[written] = b'\n';
                    written += 1;
                }
                return written;
            }
            cur += 1;
            start = i + 1;
        }
        i += 1;
    }
    // Field beyond line: pass through unchanged.
    let n = core::cmp::min(line.len(), out.len());
    out[..n].copy_from_slice(&line[..n]);
    n
}

/// Expand a tr-style set expression ("a-z", literal chars) into out.
/// Returns bytes written. Handles `x-y` ranges only (documented subset).
pub fn expand_set(spec: &[u8], out: &mut [u8]) -> usize {
    let mut n = 0;
    let mut i = 0;
    while i < spec.len() {
        if i + 2 < spec.len() && spec[i + 1] == b'-' {
            let lo = spec[i];
            let hi = spec[i + 2];
            if lo <= hi {
                let mut c = lo;
                loop {
                    if n < out.len() {
                        out[n] = c;
                        n += 1;
                    }
                    if c == hi {
                        break;
                    }
                    c += 1;
                }
                i += 3;
                continue;
            }
        }
        if n < out.len() {
            out[n] = spec[i];
            n += 1;
        }
        i += 1;
    }
    n
}

/// Build a 256-byte translation table: bytes in `from` map to the
/// corresponding byte in `to` (last `to` byte repeats, GNU style).
pub fn build_tr_map(from: &[u8], to: &[u8], map: &mut [u8; 256]) {
    for i in 0..256 {
        map[i] = i as u8;
    }
    if from.is_empty() || to.is_empty() {
        return;
    }
    for (i, &f) in from.iter().enumerate() {
        let t = to[core::cmp::min(i, to.len() - 1)];
        map[f as usize] = t;
    }
}

/// Byte-set membership for tr -d.
pub fn build_delete_set(set: &[u8], out: &mut [bool; 256]) {
    for i in 0..256 {
        out[i] = false;
    }
    for &b in set {
        out[b as usize] = true;
    }
}

/// Civil-from-days conversion (Howard Hinnant's algorithm, standard
/// proleptic Gregorian math). Returns (year, month, day).
pub fn civil_from_days(z_in: i64) -> (i64, u32, u32) {
    let z = z_in + 719468;
    let era = if z >= 0 { z } else { z - 146096 } / 146097;
    let doe = (z - era * 146097) as u64; // [0, 146096]
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; // [0, 399]
    let y = yoe as i64 + era * 400;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100); // [0, 365]
    let mp = (5 * doy + 2) / 153; // [0, 11]
    let d = (doy - (153 * mp + 2) / 5 + 1) as u32; // [1, 31]
    let m = if mp < 10 { mp + 3 } else { mp - 9 } as u32; // [1, 12]
    (if m <= 2 { y + 1 } else { y }, m, d)
}

/// Simple glob matcher supporting '*' and '?' over bytes.
pub fn glob_match(pattern: &[u8], text: &[u8]) -> bool {
    // Iterative wildcard matcher with single-star backtracking.
    let (mut p, mut t) = (0usize, 0usize);
    let (mut star_p, mut star_t) = (usize::MAX, 0usize);
    while t < text.len() {
        if p < pattern.len() && (pattern[p] == b'?' || pattern[p] == text[t]) {
            p += 1;
            t += 1;
        } else if p < pattern.len() && pattern[p] == b'*' {
            star_p = p;
            star_t = t;
            p += 1;
        } else if star_p != usize::MAX {
            p = star_p + 1;
            star_t += 1;
            t = star_t;
        } else {
            return false;
        }
    }
    while p < pattern.len() && pattern[p] == b'*' {
        p += 1;
    }
    p == pattern.len()
}

pub fn cmp_bytes(a: &[u8], b: &[u8]) -> core::cmp::Ordering {
    let n = core::cmp::min(a.len(), b.len());
    for i in 0..n {
        if a[i] != b[i] {
            return a[i].cmp(&b[i]);
        }
    }
    a.len().cmp(&b.len())
}
