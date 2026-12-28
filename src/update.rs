// The release page is public. Only a signed catalogue may name a new version.
// No update request contains preferences, an installation ID, speech or text.
use ed25519_dalek::{Signature, VerifyingKey};
use sha2::{Digest, Sha256};
use std::{
    fs,
    path::Path,
    process::Command,
    sync::atomic::{AtomicBool, Ordering},
};
type Result<T> = std::result::Result<T, Box<dyn std::error::Error>>;
const ROOT: &str = "https://github.com/viamindev/pepekey/releases";
const CURRENT: &str = env!("CARGO_PKG_VERSION");
const KEY: &str = include_str!("updates.pub");
static BUSY: AtomicBool = AtomicBool::new(false);

fn version(s: &str) -> Option<u32> {
    let mut parts = s.split('.');
    let mut v = 0;
    for _ in 0..3 {
        let p = parts.next()?;
        let digit = p.parse::<u8>().ok()?;
        if digit.to_string() != p {
            return None;
        }
        v = (v << 8) + digit as u32;
    }
    parts.next().is_none().then_some(v)
}
fn hex<const N: usize>(s: &str) -> Result<[u8; N]> {
    if !s.is_ascii() || s.len() != 2 * N {
        return Err("invalid length".into());
    }
    let mut bytes = [0; N];
    for (i, b) in bytes.iter_mut().enumerate() {
        *b = u8::from_str_radix(&s[i * 2..i * 2 + 2], 16)?;
    }
    Ok(bytes)
}
struct Release {
    code: u32,
    tag: String,
    file: String,
    hash: [u8; 32],
}
fn verify(data: &str, key: [u8; 32], suffix: &str) -> Result<Release> {
    let (signature, body) = data.split_once('\n').ok_or("unsigned")?;
    VerifyingKey::from_bytes(&key)?
        .verify_strict(body.as_bytes(), &Signature::from_bytes(&hex(signature)?))?;
    let mut lines = body.lines();
    let tag = lines
        .next()
        .and_then(|v| v.strip_prefix("PepeKey v"))
        .ok_or("wrong product")?;
    let code = version(tag).ok_or("bad version")?;
    let file = format!("PepeKey-{tag}-{suffix}");
    let hash = lines
        .filter_map(|l| l.split_once("  "))
        .find(|(_, f)| *f == file)
        .ok_or("missing platform")?
        .0;
    Ok(Release {
        code,
        tag: tag.to_owned(),
        file,
        hash: hex(hash)?,
    })
}
fn curl() -> Result<Command> {
    #[cfg(windows)]
    {
        use std::{
            ffi::OsString,
            os::windows::{ffi::OsStringExt, process::CommandExt},
        };
        extern "system" {
            fn GetSystemDirectoryW(buf: *mut u16, len: u32) -> u32;
        }
        let mut path = [0u16; 512];
        let n = unsafe { GetSystemDirectoryW(path.as_mut_ptr(), path.len() as u32) } as usize;
        if n == 0 || n >= path.len() {
            return Err("system directory".into());
        }
        let mut cmd = Command::new(
            std::path::PathBuf::from(OsString::from_wide(&path[..n])).join("curl.exe"),
        );
        cmd.creation_flags(0x08000000);
        Ok(cmd)
    }
    #[cfg(not(windows))]
    {
        Ok(Command::new("/usr/bin/curl"))
    }
}
fn fetch(url: &str, out: &Path, small: bool) -> Result<()> {
    let (limit, seconds) = if small {
        ("16384", "15")
    } else {
        ("167772160", "300")
    };
    let status = curl()?
        .args([
            "-q",
            "--proto",
            "=https",
            "--proto-redir",
            "=https",
            "-fsL",
            "--connect-timeout",
            "8",
            "--max-time",
            seconds,
            "--max-filesize",
            limit,
            "-o",
        ])
        .arg(out)
        .arg(url)
        .status()?;
    if !status.success() || fs::metadata(out)?.len() > limit.parse()? {
        return Err("download failed".into());
    }
    Ok(())
}
fn suffix(exe: &Path) -> &'static str {
    if cfg!(target_os = "macos") {
        "arm64.zip"
    } else if cfg!(windows) {
        "windows-x64-setup.exe"
    } else if exe == Path::new("/opt/pepekey/pepekey") {
        "linux-x86_64.deb"
    } else {
        "linux-x86_64.tar.gz"
    }
}

#[cfg(unix)]
fn run(command: &mut Command) -> Result<()> {
    if command.status()?.success() {
        Ok(())
    } else {
        Err("update command failed".into())
    }
}
#[cfg(unix)]
fn replace(old: &Path, new: &Path, backup: &Path) -> Result<()> {
    fs::rename(old, backup)?;
    if let Err(e) = fs::rename(new, old) {
        fs::rename(backup, old)?;
        return Err(e.into());
    }
    Ok(())
}
#[cfg(target_os = "macos")]
fn apply(exe: &Path, package: &Path) -> Result<()> {
    let app = exe.ancestors().nth(3).ok_or("missing bundle")?;
    if app.extension().is_none_or(|e| e != "app") || !exe.ends_with("Contents/MacOS/PepeKey") {
        return Err("invalid installation".into());
    }
    let dir = tempfile::Builder::new()
        .prefix(".pepekey-")
        .tempdir_in(app.parent().ok_or("no parent")?)?;
    let new = dir.path().join("PepeKey.app");
    run(Command::new("/usr/bin/ditto")
        .args(["-x", "-k"])
        .arg(package)
        .arg(dir.path()))?;
    run(Command::new("/usr/bin/codesign")
        .args(["--verify", "--strict"])
        .arg(&new))?;
    if !new.join("Contents/MacOS/PepeKey").is_file() {
        return Err("bad bundle".into());
    }
    // Keep a recoverable backup even if a filesystem error prevents rollback.
    let staging = dir.keep();
    let backup = staging.join("previous.app");
    replace(app, &new, &backup)?;
    if let Err(e) = run(Command::new("/usr/bin/open").arg("-n").arg(app)) {
        replace(app, &backup, &new)?;
        return Err(e);
    }
    let _ = fs::remove_dir_all(staging);
    Ok(())
}
#[cfg(target_os = "linux")]
fn apply(exe: &Path, package: &Path) -> Result<()> {
    use std::os::unix::process::CommandExt;
    if suffix(exe).ends_with(".deb") {
        run(Command::new("/usr/bin/pkexec")
            .args(["/usr/bin/dpkg", "-i"])
            .arg(package))?;
    } else {
        let root = exe.parent().ok_or("no parent")?;
        if !root.join("models").is_dir() || !exe.ends_with("pepekey") {
            return Err("unknown installation".into());
        }
        let stage = tempfile::Builder::new()
            .prefix(".pepekey-")
            .tempdir_in(root)?;
        run(Command::new("/usr/bin/tar")
            .arg("-xzf")
            .arg(package)
            .arg("-C")
            .arg(stage.path()))?;
        let new = stage.path().join("pepekey");
        let files = [
            "LICENSE",
            "LICENSE-nnnoiseless",
            "NOTICE.md",
            "THIRD-PARTY.txt",
            "pepekey.png",
            "models/en-ru-uk.tzf.gz",
            "models/tinypar.tpar.gz",
            "models/silero_vad.onnx.gz",
            "pepekey",
        ];
        if files
            .iter()
            .any(|f| !new.join(f).is_file() || !root.join(f).is_file())
        {
            return Err("incomplete package".into());
        }
        let stage = stage.keep();
        for (i, f) in files.iter().enumerate() {
            if let Err(e) = replace(&root.join(f), &new.join(f), &stage.join(i.to_string())) {
                for j in (0..i).rev() {
                    fs::rename(stage.join(j.to_string()), root.join(files[j]))?;
                }
                return Err(e);
            }
        }
        let _ = fs::remove_dir_all(stage);
    }
    let _ = fs::remove_file(package);
    if let Some(dir) = package.parent() {
        let _ = fs::remove_dir(dir);
    }
    Err(Command::new(exe).exec().into())
}
#[cfg(windows)]
fn apply(exe: &Path, package: &Path) -> Result<()> {
    use std::os::windows::process::CommandExt;
    let folder = exe
        .parent()
        .ok_or("no parent")?
        .to_str()
        .ok_or("path encoding")?;
    if !exe.ends_with("PepeKey.exe") || !exe.parent().unwrap().join("models").is_dir() {
        return Err("unknown installation".into());
    }
    // NSIS requires /D to be the last argument, unquoted even with spaces.
    Command::new(package)
        .env(
            "PEPEKEY_UPDATE_TEMP",
            package
                .parent()
                .and_then(Path::file_name)
                .ok_or("temporary folder")?,
        )
        .args(["/S", "/UPDATE"])
        .raw_arg(format!("/D={folder}"))
        .spawn()?;
    Ok(())
}
// The NSIS child holds its own image open. Its relaunched app can remove
// exactly that image after Setup exits, without recursively deleting anything.
#[cfg(windows)]
fn clean_setup() {
    let Ok(name) = std::env::var("PEPEKEY_UPDATE_TEMP") else {
        return;
    };
    if !name.starts_with("PepeKey-")
        || !name
            .bytes()
            .all(|c| c.is_ascii_alphanumeric() || c == b'-' || c == b'_')
    {
        return;
    }
    let dir = std::env::temp_dir().join(name);
    if dir
        .symlink_metadata()
        .map_or(true, |m| !m.is_dir() || m.is_symlink())
    {
        return;
    }
    let setup = dir.join(format!("PepeKey-{CURRENT}-windows-x64-setup.exe"));
    for _ in 0..15 {
        match fs::remove_file(&setup) {
            Ok(()) => {
                let _ = fs::remove_dir(&dir);
                return;
            }
            Err(e) if e.kind() == std::io::ErrorKind::PermissionDenied => {
                std::thread::sleep(std::time::Duration::from_millis(200))
            }
            _ => return,
        }
    }
}
fn perform(requested: u32) -> Result<i32> {
    #[cfg(windows)]
    clean_setup();
    let exe = std::env::current_exe()?;
    let dir = tempfile::Builder::new().prefix("PepeKey-").tempdir()?;
    let catalogue = dir.path().join("updates.txt");
    fetch(
        &format!("{ROOT}/latest/download/updates.txt"),
        &catalogue,
        true,
    )?;
    let release = verify(
        &fs::read_to_string(&catalogue)?,
        hex(KEY.trim())?,
        suffix(&exe),
    )?;
    fs::remove_file(catalogue)?;
    if release.code <= version(CURRENT).ok_or("current version")? {
        return Ok(0);
    }
    if requested != release.code {
        return Ok(release.code as i32);
    }
    let package = dir.path().join(&release.file);
    fetch(
        &format!("{ROOT}/download/v{}/{}", release.tag, release.file),
        &package,
        false,
    )?;
    let mut hash = Sha256::new();
    {
        use std::io::Read;
        let mut file = fs::File::open(&package)?;
        let mut chunk = [0; 65536];
        loop {
            let bytes = file.read(&mut chunk)?;
            if bytes == 0 {
                break;
            }
            hash.update(&chunk[..bytes]);
        }
    }
    if hash.finalize()[..] != release.hash {
        return Err("package mismatch".into());
    }
    apply(&exe, &package)?;
    #[cfg(windows)]
    {
        let _ = dir.keep();
    }
    Ok(-2)
}
// UI dispatches the result on its own thread. The callback never owns strings.
#[no_mangle]
pub extern "C" fn update_pepekey(requested: u32, notify: extern "C" fn(i32)) {
    if BUSY.swap(true, Ordering::AcqRel) {
        return;
    }
    if std::thread::Builder::new()
        .spawn(move || {
            let result = perform(requested).unwrap_or(-1);
            BUSY.store(false, Ordering::Release);
            notify(result);
        })
        .is_err()
    {
        BUSY.store(false, Ordering::Release);
        notify(-1);
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    #[ignore = "requires a complete signed release in dist"]
    fn check_distribution() {
        let data = fs::read_to_string("dist/updates.txt").unwrap();
        for kind in [
            "arm64.zip",
            "windows-x64.zip",
            "windows-x64-setup.exe",
            "linux-x86_64.deb",
            "linux-x86_64.tar.gz",
        ] {
            let item = verify(&data, hex(KEY.trim()).unwrap(), kind).unwrap();
            assert_eq!(item.tag, CURRENT);
            let digest = Sha256::digest(fs::read(Path::new("dist").join(&item.file)).unwrap());
            assert_eq!(digest[..], item.hash);
        }
    }
    #[test]
    #[ignore = "requires GitHub Latest to match this build"]
    fn published_catalogue() {
        assert_eq!(perform(0).unwrap(), 0);
    }
    #[test]
    fn versions() {
        assert!(version("1.11.0") > version("1.9.9"));
        for bad in ["1.0", "1.0.0-rc", "1.0.0.0", "../1.0", "1.01.0", "1.0.999"] {
            assert_eq!(version(bad), None);
        }
    }
    #[test]
    fn authorization() {
        use ed25519_dalek::{Signer, SigningKey};
        let key = SigningKey::from_bytes(&[42; 32]);
        let public = key.verifying_key().to_bytes();
        let body = format!(
            "PepeKey v1.5.5\n{}  PepeKey-1.5.5-arm64.zip\n",
            "aa".repeat(32)
        );
        let sig = key
            .sign(body.as_bytes())
            .to_bytes()
            .map(|b| format!("{b:02x}"))
            .join("");
        let text = format!("{sig}\n{body}");
        assert_eq!(verify(&text, public, "arm64.zip").unwrap().hash, [0xaa; 32]);
        assert!(verify(&text.replace("1.5.5", "9.9.9"), public, "arm64.zip").is_err());
        assert!(verify(&text, public, "other").is_err());
        assert!(verify(&text, [0; 32], "arm64.zip").is_err());
    }
    #[cfg(unix)]
    #[test]
    fn restores_previous_on_failure() {
        let root = tempfile::tempdir().unwrap();
        let file = root.path().join("live");
        fs::write(&file, b"original").unwrap();
        assert!(replace(
            &file,
            &root.path().join("missing"),
            &root.path().join("backup")
        )
        .is_err());
        assert_eq!(fs::read(file).unwrap(), b"original");
    }
}
