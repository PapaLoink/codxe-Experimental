"""Build a local Xbox 360 install from a user's verified WaW TU7 inputs."""

import argparse
from hashlib import sha256
import os
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

import bsdiff4

from ffpack import decode_bytes, encode


ROOT = Path(__file__).resolve().parent
BOTLOADER = ROOT / "botloader"
INSTALL_HOLD = ROOT / "DO-NOT-INSTALL.txt"
STOCK_IMAGE_HASH = "9463e1e3b4f36e67044e3ec51c98ce2d64f67405f3167385384d194a9940d9e8"
MENU_HASHES = {
    "ui_mp.ff": (
        "22b0d2c1bbafbeec51875096e5e637da29eaf3dcbf93be7008d9ab4669f191c5",
        "f4b4ff58d3e310a035858405e761baf7fbe9654e78794187ca90adc022afadd5",
    ),
    "code_post_gfx_mp.ff": (
        "f15d0d43dcc051c9b2704d328146779d641f41e0b8040f2e2e29311723e7b61a",
        "43b6c8ee8d328b9a6ee658cd5f765a3d9173e9bd1e27899eab36c4d474b64f2b",
    ),
}
CALLBACK_NAME = "maps/mp/gametypes/_callbacksetup.gsc"
CALLBACK_STOCK_HASH = "0c6fd4f88bf6983dc4cc3930fa00937ecac0c184273dec7647df437138c8ca63"
CALLBACK_PATCHED_HASH = "a6b8df9a9ee36ae46028804cb526a86c1e8c6931e221f8688e02be7deeaffc7a"


def verified(data, expected, label):
    if sha256(data).hexdigest() != expected:
        raise ValueError(f"Unexpected contents for {label}. Use the matching TU7 files.")
    return data


def apply_menus(inputs):
    for name, (stock_hash, patched_zone_hash) in MENU_HASHES.items():
        stock = verified((inputs / name).read_bytes(), stock_hash, name)
        patch = (ROOT / "patches" / f"{name}.bsdiff").read_bytes()
        zone = verified(bsdiff4.patch(decode_bytes(stock), patch), patched_zone_hash, f"patched {name} zone")
        patched = encode(stock, zone)
        if decode_bytes(patched) != zone:
            raise ValueError(f"Fastfile round trip failed for {name}")
        yield name, patched


def apply_callback(inputs):
    zone = decode_bytes((inputs / "common_mp.ff").read_bytes())
    token = CALLBACK_NAME.encode("ascii") + b"\0"
    if zone.count(token) != 1:
        raise ValueError("The stock multiplayer callback was not found unambiguously in common_mp.ff")
    start = zone.index(token) + len(token)
    end = zone.index(0, start)
    stock = verified(zone[start:end], CALLBACK_STOCK_HASH, CALLBACK_NAME)
    patch = (ROOT / "patches" / "_callbacksetup.gsc.bsdiff").read_bytes()
    return verified(bsdiff4.patch(stock, patch), CALLBACK_PATCHED_HASH, "patched multiplayer callback")


def build_native(stock, stage):
    env = os.environ.copy()
    env["WAW_BUILD_PYTHON"] = sys.executable
    env["WAW_TU7_IMAGE"] = str(stock)
    run([env.get("COMSPEC", "cmd.exe"), "/d", "/c", "build_native.bat"], cwd=ROOT / "native", env=env, check=True)
    image = stage / "patched.bin"
    run([sys.executable, str(ROOT / "patch_native.py"), str(stock), str(image)], check=True)
    patch = stage / "4156081C_4AD7C0EE.bin"
    run([sys.executable, str(ROOT / "make_botsfile.py"), str(stock), str(image), "82000000", "4156081C", "4AD7C0EE", str(patch)], check=True)
    return patch.read_bytes()


def build_loader():
    msbuild = Path(os.environ["WINDIR"]) / "Microsoft.NET" / "Framework" / "v4.0.30319" / "MSBuild.exe"
    run([
        str(msbuild), "botloader.vcxproj", "/t:Rebuild", "/p:Configuration=Release",
        "/p:Platform=Xbox 360", "/p:TrackFileAccess=false", "/nologo",
    ], cwd=BOTLOADER, check=True)
    return (BOTLOADER / "build" / "bin" / "botloader.xex").read_bytes()


def build_package(inputs, output):
    if output.exists():
        raise FileExistsError(f"Use a new output directory: {output}")
    stock = inputs / "tu7_image.bin"
    verified(stock.read_bytes(), STOCK_IMAGE_HASH, stock.name)
    menus = dict(apply_menus(inputs))
    callback = apply_callback(inputs)

    hdd = Path("Hdd")
    game = Path("Game")
    mod = game / "_codxe" / "mods" / "bot_warfare"
    output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output.parent) as work:
        temp = Path(work)
        files = {
            hdd / "botloader.xex": build_loader(),
            hdd / "bots" / "4156081C_4AD7C0EE.bin": build_native(stock, temp),
            mod / CALLBACK_NAME: callback,
            game / "ui_xp.cfg": b"exec _codxe/mods/bot_warfare/ui_xp.cfg\nexec _codxe/mods/bot_warfare/ui_stats.cfg\n",
            mod / "ui_xp.cfg": b"// Generated locally as offline progression is saved.\n",
            mod / "ui_stats.cfg": b"// Fresh offline stats.\n",
        }
        files.update({game / name: data for name, data in menus.items()})
        for name in ("bot_spawn.gsc", "waw_xp.gsc"):
            files[mod / "scripts" / "mp" / name] = (ROOT / "scripts" / name).read_bytes()
        if INSTALL_HOLD.is_file():
            files[Path(INSTALL_HOLD.name)] = INSTALL_HOLD.read_bytes()

        package = temp / "install"
        for name, data in files.items():
            target = package / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
        (package / mod / "profiles").mkdir()
        manifest = [f"{sha256(data).hexdigest()}  {name.as_posix()}" for name, data in sorted(files.items())]
        (package / "SHA256SUMS.txt").write_text("\n".join(manifest) + "\n", encoding="ascii")
        package.rename(output)


def main():
    hold = INSTALL_HOLD.read_text(encoding="utf-8").strip() if INSTALL_HOLD.is_file() else None
    parser = argparse.ArgumentParser(description=__doc__, epilog=hold)
    parser.add_argument("inputs", type=Path, help="directory containing the four stock TU7 build inputs")
    parser.add_argument("output", type=Path, help="new directory for the local-only install tree")
    args = parser.parse_args()
    if hold:
        print(hold, file=sys.stderr)
    build_package(args.inputs.resolve(), args.output.resolve())


if __name__ == "__main__":
    main()
