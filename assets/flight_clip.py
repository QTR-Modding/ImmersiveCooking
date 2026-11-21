from struct import pack, unpack


FLIGHT_FRAME_RATE = 60
CARRIER_BONE = 33
BLOCK_FRAME_LIMIT = 256
HAVOK_CLASSES = (
    ("hkClass", 0x75585EF6),
    ("hkClassMember", 0x5C7EA4C2),
    ("hkClassEnum", 0x8A3609CF),
    ("hkClassEnumItem", 0xCE6F8A6C),
    ("hkRootLevelContainer", 0x2772C11E),
    ("hkaAnimationContainer", 0x8DC20333),
    ("hkaSplineCompressedAnimation", 0x792EE0BB),
    ("hkaInterleavedUncompressedAnimation", 0x930AF031),
    ("hkaAnimationBinding", 0x66EAC971),
    ("hkMemoryResourceContainer", 0x4762F92A),
)
RIGHTWARD_KEYS = (
    0, 3450, 6899, 10348, 13797, 17247, 20695, 24145, 27594, 31043,
    34492, 37942, 41390, 44840, 48289, 51738, 55187, 58637, 62085, 65535,
)
FORWARD_KEYS = (
    0, 3449, 6899, 10348, 13797, 17247, 20695, 24144, 27594, 31043,
    34492, 37941, 41391, 44840, 48289, 51738, 55187, 58636, 62086, 65535,
)
DESCENT_KEYS = (
    65535, 62685, 59769, 56786, 53736, 50620, 47437, 44188, 40872, 37489,
    34040, 30524, 26942, 23292, 19577, 15795, 11946, 8031, 4049, 0,
)
ASCENT_KEYS = (
    0, 3763, 7491, 11185, 14843, 18467, 22055, 25609, 29128, 32612,
    36061, 39476, 42855, 46200, 49510, 52784, 56024, 59229, 62400, 65535,
)


def hk_array(size):
    return pack("<QII", 0, size, size | 0x80000000)


def section_header(name, address, local_fixups, global_fixups, virtual_fixups, end):
    return pack(
        "<19sB7I", name.encode("ascii"), 0xFF, address,
        local_fixups, global_fixups, virtual_fixups, end, end, end,
    )


def pack_flight_clip(track_data: bytes, frame_count: int) -> bytes:
    class_names = bytearray()
    class_offsets = {}
    for name, signature in HAVOK_CLASSES:
        class_offsets[name] = len(class_names) + 5
        class_names.extend(pack("<IB", signature, 9) + name.encode("ascii") + b"\0")
    class_names.extend(b"\xff" * (-len(class_names) % 16))

    data = bytearray()

    def append(item, alignment=16):
        offset = len(data)
        data.extend(item)
        data.extend(bytes(-len(data) % alignment))
        return offset

    root = append(hk_array(2))
    variants = append(bytes(6 * 8))
    animation_label = append(b"Merged Animation Container\0", 2)
    animation_class = append(b"hkaAnimationContainer\0", 2)
    resource_label = append(b"Resource Data\0", 2)
    resource_class = append(b"hkMemoryResourceContainer\0")

    container = append(bytes(16) + hk_array(0) + hk_array(1) + hk_array(1) + hk_array(0) + hk_array(0))
    animation_pointer = append(bytes(8), 8)
    binding_pointer = append(bytes(8))

    frame_duration = unpack("<f", pack("<f", 1 / FLIGHT_FRAME_RATE))[0]
    block_duration = (BLOCK_FRAME_LIMIT - 1) * frame_duration
    track_size = len(track_data) + (-len(track_data) % 16)
    animation = append(
        bytes(16)
        + pack("<IfIIQ", 5, (frame_count - 1) / FLIGHT_FRAME_RATE, 1, 0, 0)
        + hk_array(1)
        + pack("<4I3f4x", frame_count, 1, BLOCK_FRAME_LIMIT, 4, block_duration, 1 / block_duration,
               frame_duration)
        + hk_array(1) + hk_array(1) + hk_array(0) + hk_array(0) + hk_array(track_size)
        + pack("<I", 0)
    )
    annotation = append(bytes(8) + hk_array(0) + b"\0")
    block_offsets = append(pack("<I", 0))
    float_block_offsets = append(pack("<I", len(track_data)))
    track = append(track_data)

    binding = append(bytes(32) + hk_array(1) + hk_array(0) + b"\0")
    skeleton_name = append(b"NPC Root [Root]\0")
    bone_index = append(pack("<h", CARRIER_BONE))
    resource = append(bytes(32) + hk_array(0) + hk_array(0))
    resource_name = append(b"\0")

    local_fixups = (
        (root, variants),
        (variants, animation_label),
        (variants + 8, animation_class),
        (variants + 24, resource_label),
        (variants + 32, resource_class),
        (container + 32, animation_pointer),
        (container + 48, binding_pointer),
        (animation + 40, annotation),
        (animation + 88, block_offsets),
        (animation + 104, float_block_offsets),
        (animation + 152, track),
        (annotation, annotation + 24),
        (binding + 16, skeleton_name),
        (binding + 32, bone_index),
        (resource + 16, resource_name),
    )
    global_fixups = (
        (variants + 16, container),
        (variants + 40, resource),
        (animation_pointer, animation),
        (binding_pointer, binding),
        (binding + 24, animation),
    )
    virtual_fixups = (
        (root, "hkRootLevelContainer"),
        (container, "hkaAnimationContainer"),
        (animation, "hkaSplineCompressedAnimation"),
        (binding, "hkaAnimationBinding"),
        (resource, "hkMemoryResourceContainer"),
    )
    local_fixups_start = len(data)
    for source, target in local_fixups:
        data.extend(pack("<II", source, target))
    data.extend(b"\xff" * 8)
    global_fixups_start = len(data)
    for source, target in global_fixups:
        data.extend(pack("<III", source, 2, target))
    data.extend(b"\xff" * 12)
    virtual_fixups_start = len(data)
    for source, name in virtual_fixups:
        data.extend(pack("<III", source, 0, class_offsets[name]))
    data.extend(b"\xff" * 12)

    header = pack(
        "<4I4B5I16sIi", 0x57E0E057, 0x10C0C010, 0, 8, 8, 1, 0, 1,
        3, 2, 0, 0, class_offsets["hkRootLevelContainer"], b"hk_2010.2.0-r1\0\xff", 0, -1,
    )
    class_start = len(header) + 3 * 48
    class_size = len(class_names)
    data_start = class_start + class_size
    return (
        header
        + section_header("__classnames__", class_start, class_size, class_size, class_size, class_size)
        + section_header("__types__", data_start, 0, 0, 0, 0)
        + section_header("__data__", data_start, local_fixups_start, global_fixups_start, virtual_fixups_start,
                         len(data))
        + class_names
        + data
    )


def pack_translation_track(channels):
    samples = list(zip(*(keys for _, _, keys in channels), strict=True))
    samples.extend([samples[-1]] * 11)
    last_frame = len(samples) - 1
    track = bytearray(pack("<4BHB", 0x49, 0x70, 0x0F, 0, last_frame, 1))
    track.extend(bytes((0, *range(len(samples)), last_frame)))
    track.extend(bytes(-len(track) % 4))
    for minimum, maximum, _ in channels:
        track.extend(pack("<2f", minimum, maximum))
    for sample in samples:
        track.extend(pack("<3H", *sample))
    track.extend(bytes(-len(track) % 4))
    track.extend(pack("<3H", 0x3FFF, 0x3FFF, 0xF717))
    track.extend(bytes(-len(track) % 4))
    return bytes(track), len(samples)


def write_flight_clips(output):
    x, y, z = 2.0693986, 34.909618, 91.960991
    flight_frames = len(DESCENT_KEYS) - 1
    decreasing_keys = tuple(round(65535 * frame / flight_frames) for frame in range(flight_frames, -1, -1))
    left = (-256, x, decreasing_keys)
    back = (-256, y, decreasing_keys)
    down = (-128, z, DESCENT_KEYS)
    clips = {
        "A": (left, back, down),
        "B": ((x, 1792, RIGHTWARD_KEYS), back, down),
        "C": (left, (y, 1792, FORWARD_KEYS), down),
        "D": (left, back, (z, 512, ASCENT_KEYS)),
    }
    output.mkdir(parents=True, exist_ok=True)
    for letter, channels in clips.items():
        track, frame_count = pack_translation_track(channels)
        (output / f"IngredientFlight{letter}.hkx").write_bytes(pack_flight_clip(track, frame_count))
