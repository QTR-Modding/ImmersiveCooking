import os
from hashlib import sha256
from pathlib import Path
from shutil import copytree
from subprocess import run
from tempfile import TemporaryDirectory

from hand_motion_inputs import load_archive_members, skyrim_data_dir


MESH_HASHES = {
    rb"meshes\furniture\smallcookingpot.nif": (
        "58aa82f1fbb61e7ad0aa2310efd756eaa3c5f5693f7c20ae43db4d6e079cc3f6",
        "09a10e149edf13c8e0e56813ba6dafbdb0ba0c9695d08c262ab8e7450027e798",
    ),
    rb"meshes\dlc01\effects\lavashimmer01.nif": ("f535d41244ffdbc958e49a14741ed19f9bef1c6a68bf36efc226f210217197f5",),
    rb"meshes\clutter\woodfires\campfire01burning.nif": (
        "2cabc6bd55eae67600b6da9f21eb29fe61c17a755ad50238cb6a2347f20c8814",
        "1eab6440544eb782fe36ee06fde3964ef03b77f01738ecee5700dba795b9efec",
    ),
}
NIFLY_SHARP_HASH = "b8410282cbc48388e07c1099a7fda79f1533410f6a3e1c2e3ddbe0818d76ea22"


def write_mesh_assets(output, nifly_sharp_dll):
    if sha256(nifly_sharp_dll.read_bytes()).hexdigest() != NIFLY_SHARP_HASH:
        raise ValueError(f"{nifly_sharp_dll} must match NiflySharp 1.1.0 for .NET 8.")

    sources = load_archive_members(skyrim_data_dir() / "Skyrim - Meshes0.bsa", MESH_HASHES)
    with TemporaryDirectory() as directory:
        staging = Path(directory)
        for name, data in sources.items():
            (staging / name.rsplit(b"\\", 1)[-1].decode("ascii")).write_bytes(data)

        meshes = staging / "meshes"
        run(
            [
                os.environ.get("IMMERSIVE_COOKING_POWERSHELL", "pwsh"),
                "-NoProfile", "-NonInteractive", "-File", str(Path(__file__).with_name("cookware_meshes.ps1")),
                "-NiflySharp", str(nifly_sharp_dll.resolve()),
                "-SourceDirectory", str(staging),
                "-OutputDirectory", str(meshes),
            ],
            check=True,
        )

        copytree(meshes, output, dirs_exist_ok=True)
