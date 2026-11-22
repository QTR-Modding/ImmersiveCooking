import os
import sys
from argparse import ArgumentParser
from hashlib import sha256
from io import BytesIO
from pathlib import Path
from shutil import which
from subprocess import CalledProcessError, TimeoutExpired, run
from tempfile import TemporaryDirectory
from urllib.request import urlopen
from zipfile import BadZipFile, ZipFile

POWERSHELL_VERSION = "7.6.6"
POWERSHELL_HASH = "02fe458be20493fbdf43f61ea20610b811ee6c738ab1676c61b9cfcd1a33c860"
NIFLY_VERSION = "1.1.0"


def download(url):
    try:
        with urlopen(url, timeout=60) as response:
            return response.read()
    except OSError as error:
        raise ValueError(f"Could not download {url}: {error}") from error


def find_powershell(staging):
    program_files = os.environ.get("ProgramFiles")
    installed = Path(program_files) / "PowerShell" / "7" / "pwsh.exe" if program_files else None
    for executable in (which("pwsh"), installed):
        if not executable:
            continue
        try:
            result = run(
                [executable, "-NoProfile", "-NonInteractive", "-Command",
                 "if ($PSVersionTable.PSVersion -lt [version]'7.4') { exit 1 }"],
                capture_output=True, timeout=10,
            )
        except (OSError, TimeoutExpired):
            continue
        if result.returncode == 0:
            return Path(executable)

    if os.name != "nt":
        raise ValueError("Install PowerShell 7.4 or newer to generate meshes.")
    print(f"Downloading PowerShell {POWERSHELL_VERSION} for this run.", flush=True)
    release = f"https://github.com/PowerShell/PowerShell/releases/download/v{POWERSHELL_VERSION}"
    package = download(f"{release}/PowerShell-{POWERSHELL_VERSION}-win-x64.zip")
    if sha256(package).hexdigest() != POWERSHELL_HASH:
        raise ValueError(f"The downloaded PowerShell {POWERSHELL_VERSION} archive failed verification.")
    directory = staging / "powershell"
    with ZipFile(BytesIO(package)) as archive:
        archive.extractall(directory)
    return directory / "pwsh.exe"


def main():
    sys.dont_write_bytecode = True
    from assets.hand_motion_inputs import PYNIFLY_HASHES, PYNIFLY_REVISION, skyrim_data_dir

    parser = ArgumentParser(description="Generate Immersive Cooking's meshes and Nemesis_Engine folders.")
    parser.add_argument("output", type=Path, help="Folder to put the generated files in")
    args = parser.parse_args()

    try:
        environment = os.environ.copy()
        environment["SKYRIM_DATA_DIR"] = str(skyrim_data_dir())
        with TemporaryDirectory() as directory:
            staging = Path(directory)
            if not environment.get("PYNIFLY_ROOT"):
                source = f"https://raw.githubusercontent.com/BadDogSkyrim/PyNifly/{PYNIFLY_REVISION}/io_scene_nifly/hkx"
                pynifly = staging / "pynifly"
                pynifly.mkdir()
                for name in PYNIFLY_HASHES:
                    (pynifly / f"{name}.py").write_bytes(download(f"{source}/{name}.py"))
                environment["PYNIFLY_ROOT"] = str(pynifly)

            package = download(f"https://api.nuget.org/v3-flatcontainer/nifly/{NIFLY_VERSION}/nifly.{NIFLY_VERSION}.nupkg")
            nifly = staging / "NiflySharp.dll"
            with ZipFile(BytesIO(package)) as archive:
                nifly.write_bytes(archive.read("lib/net8.0/NiflySharp.dll"))

            environment["IMMERSIVE_COOKING_POWERSHELL"] = str(find_powershell(staging).absolute())
            if os.name == "nt":
                environment["PSExecutionPolicyPreference"] = "Bypass"
            generator = Path(__file__).resolve().parent / "assets" / "generate_portable_cooking_behavior.py"
            run([sys.executable, "-B", str(generator), "--output", str(args.output), "--meshes", str(nifly)],
                check=True, env=environment)
    except (OSError, ValueError, BadZipFile) as error:
        parser.error(str(error))
    except CalledProcessError as error:
        raise SystemExit(error.returncode) from None


if __name__ == "__main__":
    main()
