import os
import sys
from hashlib import sha256
from pathlib import Path
from struct import pack_into, unpack, unpack_from
from tempfile import TemporaryDirectory
from types import ModuleType


PYNIFLY_REVISION = "e1caf11d2e0d40b7f70cf627a3d8fe41202b021b"
PYNIFLY_HASHES = {
    "anim_fo4": "4d1999e422732915764d13fa531404d6342e10d65f7145dffcd05abb0e79e40e",
    "anim_skyrim": "baf839fc423b2187ee4a0a180850661093ba6129b6ad0a19e63fdfcef11e0b25",
}
ANIMATION_ARCHIVE = "Skyrim - Animations.bsa"
SKELETON = rb"meshes\actors\character\character assets\skeleton.hkx"
IDLE_CLIPS = (
    rb"meshes\actors\character\animations\male\mt_idle.hkx",
    rb"meshes\actors\character\animations\female\mt_idle.hkx",
)
ANIMATION_HASHES = {
    SKELETON: "2a0bfeb030b9f1ff0c31d0d28de470ea74ddbafb199edb78f1735589f0b97d21",
    IDLE_CLIPS[0]: "18acc5a60644a5a9d3b10c6bfa1d35ce891c7687869084893ab1cc602433c18c",
    IDLE_CLIPS[1]: "2a6884e58c6db44c42c710c88476abd88b0fb5847fc2e8e20ac6f0457432e935",
}


class SkyrimAnimationCodec:
    def __init__(self, module):
        self.module = module
        self.AnimationData = module.AnimationData
        self.TrackData = module.TrackData
        self.Annotation = module.Annotation

    def encode(self, clip):
        with TemporaryDirectory() as directory:
            output = Path(directory) / "animation.hkx"
            self.module.write_skyrim_animation(str(output), clip, ptr_size=8)
            data = bytearray(output.read_bytes())

        class_names, = unpack_from("<I", data, 0x54)
        section, _, _, virtual_fixups, exports = unpack_from("<5I", data, 0xB4)
        for row in range(section + virtual_fixups, section + exports, 12):
            address, class_section, class_name = unpack_from("<3I", data, row)
            if class_section == 0 and data.startswith(b"hkaAnimationBinding\0", class_names + class_name):
                float_slots = section + address + 0x30
                count, = unpack_from("<I", data, float_slots + 8)
                if count == 0:
                    pack_into("<I", data, float_slots + 12, 0x80000000)
                return bytes(data)
        raise ValueError("PyNifly did not write an animation binding.")

    def decode(self, data):
        return self.module._parse_animation_hkx(data)


def load_codec():
    setting = os.environ.get("PYNIFLY_ROOT")
    if not setting:
        raise ValueError(f"Set PYNIFLY_ROOT to a PyNifly checkout at {PYNIFLY_REVISION}.")
    directory = Path(setting)
    nested = directory / "io_scene_nifly" / "hkx"
    if nested.is_dir():
        directory = nested

    sources = []
    for name, expected_hash in PYNIFLY_HASHES.items():
        filename = directory / f"{name}.py"
        source = filename.read_bytes().replace(b"\r\n", b"\n")
        if sha256(source).hexdigest() != expected_hash:
            raise ValueError(f"{filename} must match PyNifly commit {PYNIFLY_REVISION}.")
        sources.append((name, filename, source))

    package_name = "_immersive_cooking_pynifly"
    skyrim_module = f"{package_name}.anim_skyrim"
    if skyrim_module not in sys.modules:
        package = ModuleType(package_name)
        package.__path__ = []
        sys.modules[package_name] = package
        for name, filename, source in sources:
            module = ModuleType(f"{package_name}.{name}")
            module.__package__ = package_name
            module.__file__ = str(filename)
            sys.modules[module.__name__] = module
            exec(compile(source, str(filename), "exec"), module.__dict__)
    return SkyrimAnimationCodec(sys.modules[skyrim_module])


def skyrim_data_dir():
    setting = os.environ.get("SKYRIM_DATA_DIR")
    if setting:
        return Path(setting)
    if os.name == "nt":
        import winreg

        for view in (winreg.KEY_WOW64_32KEY, winreg.KEY_WOW64_64KEY):
            try:
                with winreg.OpenKey(
                    winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Bethesda Softworks\Skyrim Special Edition",
                    0, winreg.KEY_READ | view,
                ) as key:
                    directory = Path(winreg.QueryValueEx(key, "Installed Path")[0]) / "Data"
            except OSError:
                continue
            if (directory / ANIMATION_ARCHIVE).is_file():
                return directory
    raise ValueError(f"Set SKYRIM_DATA_DIR to the folder containing {ANIMATION_ARCHIVE}.")


def append_lz4_block(output, block):
    position = 0

    def length(nibble):
        nonlocal position
        count = nibble
        if nibble == 15:
            while block[position] == 255:
                count += 255
                position += 1
            count += block[position]
            position += 1
        return count

    while position < len(block):
        token = block[position]
        position += 1
        literal_size = length(token >> 4)
        literal_end = position + literal_size
        output.extend(block[position:literal_end])
        position = literal_end
        if position == len(block):
            break
        distance, = unpack_from("<H", block, position)
        position += 2
        count = length(token & 15) + 4
        if not 0 < distance <= len(output):
            raise ValueError("Invalid LZ4 match in the Skyrim animation archive.")
        matched = output[-distance:]
        output.extend((matched * ((count + distance - 1) // distance))[:count])


def unpack_animation(data):
    size, = unpack_from("<I", data)
    if data[4:8] != b"\x04\x22\x4d\x18":
        raise ValueError("Expected an LZ4 frame in the Skyrim animation archive.")
    flags = data[8]
    position = 11 + (8 if flags & 8 else 0) + (4 if flags & 1 else 0)
    output = bytearray()
    while True:
        header, = unpack_from("<I", data, position)
        position += 4
        if header == 0:
            break
        block_size = header & 0x7FFFFFFF
        block = data[position:position + block_size]
        position += block_size + (4 if flags & 16 else 0)
        if header & 0x80000000:
            output.extend(block)
        else:
            append_lz4_block(output, block)
    if len(output) != size:
        raise ValueError("Unexpected unpacked size in the Skyrim animation archive.")
    return bytes(output)


def load_reference_animations(archive):
    animations = {}
    with archive.open("rb") as stream:
        magic, version, folders_at, flags, folder_count, file_count, _, file_names_size, _ = unpack(
            "<4s8I", stream.read(36),
        )
        if magic != b"BSA\0" or version != 105 or flags & 3 != 3:
            raise ValueError(f"Expected the Skyrim Special Edition BSA format in {archive}.")
        stream.seek(folders_at)
        folder_sizes = [unpack("<QIIQ", stream.read(24))[1] for _ in range(folder_count)]
        records = []
        for count in folder_sizes:
            length = stream.read(1)[0]
            folder = stream.read(length).rstrip(b"\0").lower()
            for _ in range(count):
                _, size, address = unpack("<QII", stream.read(16))
                records.append((folder, size, address))
        file_names = stream.read(file_names_size).split(b"\0")[:-1]
        if len(records) != file_count or len(file_names) != file_count:
            raise ValueError(f"Invalid file table in {archive}.")
        for (folder, size, address), file_name in zip(records, file_names):
            name = folder + b"\\" + file_name.lower()
            if name not in ANIMATION_HASHES:
                continue
            stream.seek(address)
            data = stream.read(size & 0x3FFFFFFF)
            if flags & 256:
                data = data[data[0] + 1:]
            if bool(flags & 4) != bool(size & 0x40000000):
                data = unpack_animation(data)
            animations[name] = data
    for name, expected_hash in ANIMATION_HASHES.items():
        if name not in animations or sha256(animations[name]).hexdigest() != expected_hash:
            raise ValueError(f"{archive} does not contain the expected {name.decode('ascii')}.")
    return animations


def load_hand_motion_inputs():
    codec = load_codec()
    animations = load_reference_animations(skyrim_data_dir() / ANIMATION_ARCHIVE)
    skeleton = codec.module._parse_skeleton_hkx(animations[SKELETON])
    for pose in skeleton.reference_pose:
        pose.translation = [round(value, 6) for value in pose.translation]
        pose.rotation = [round(value, 6) for value in pose.rotation]
        pose.scale = [round(value, 6) for value in pose.scale]
    return skeleton, tuple(codec.decode(animations[name]) for name in IDLE_CLIPS), codec
