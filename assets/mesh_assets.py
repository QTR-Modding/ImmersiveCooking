from ctypes import CDLL, POINTER, Structure, byref, c_char_p, c_float, c_int, c_uint16, c_uint32, c_void_p, sizeof
from hashlib import sha256
from pathlib import Path
from shutil import copytree
from subprocess import run
from tempfile import TemporaryDirectory

from hand_motion_inputs import load_archive_members, skyrim_data_dir


SMALL_COOKING_POT = rb"meshes\furniture\smallcookingpot.nif"
MESH_HASHES = {
    SMALL_COOKING_POT: "58aa82f1fbb61e7ad0aa2310efd756eaa3c5f5693f7c20ae43db4d6e079cc3f6",
    rb"meshes\dlc01\effects\lavashimmer01.nif": "f535d41244ffdbc958e49a14741ed19f9bef1c6a68bf36efc226f210217197f5",
    rb"meshes\clutter\woodfires\campfire01burning.nif": "2cabc6bd55eae67600b6da9f21eb29fe61c17a755ad50238cb6a2347f20c8814",
}
NIFLY_HASH = "93da0fadb9327b3ba7f4c8a392d3b4b53fafdd1013846254c534691dd0567bb9"
NIFLY_SHARP_HASH = "b8410282cbc48388e07c1099a7fda79f1533410f6a3e1c2e3ddbe0818d76ea22"



class Transform(Structure):
    _fields_ = [
        ("translation", c_float * 3),
        ("rotation", (c_float * 3) * 3),
        ("scale", c_float),
    ]


class NodeBuffer(Structure):
    _fields_ = [
        ("size", c_uint16),
        ("type", c_uint16),
        ("id", c_uint32),
        ("name", c_uint32),
        ("controller", c_uint32),
        ("extras", c_uint16),
        ("flags", c_uint32),
        ("transform", Transform),
        ("collision", c_uint32),
        ("children", c_uint16),
        ("effects", c_uint16),
    ]


SIMMER_FITS = {
    "CastIronPot": (0.66, (0, 0, 9.7)),
    "MediumCastIronPot": (1.04, (0, 0, 12.4)),
    "Kettle": (1.39, (0, 0, 37.8)),
    "DwemerPot": (0.52, (0, 0, 39.6)),
    "DwemerPan": (1.27, (0, -13.75, 10.6)),
}
POT_ORIGIN = (4.75, 46.2, 53.75)
SIMMER_CHILDREN = ((0, (3,)), (3, (7,)), (7, (8, 43, 55)), (55, (67,)))
NO_BLOCK = 0xFFFFFFFF


def bind(library, name, arguments, result):
    function = getattr(library, name)
    function.argtypes = arguments
    function.restype = result
    return function


def write_fitted_simmers(library, source, output):
    load = bind(library, "load", [c_char_p], c_void_p)
    destroy = bind(library, "destroy", [c_void_p], None)
    get_node_by_id = bind(library, "getNodeByID", [c_void_p, c_int], c_void_p)
    get_node = bind(library, "getNode", [c_void_p, c_void_p, POINTER(NodeBuffer)], None)
    set_block = bind(library, "setBlock", [c_void_p, c_int, POINTER(NodeBuffer)], c_int)
    set_children = bind(library, "setNodeChildren", [c_void_p, c_int, POINTER(c_int), c_int], None)
    save = bind(library, "saveNif", [c_void_p, c_char_p], c_int)

    def read_node(pot, index):
        node = NodeBuffer()
        node.size = sizeof(NodeBuffer)
        get_node(pot, get_node_by_id(pot, index), byref(node))
        return node

    output.mkdir(parents=True, exist_ok=True)
    source_path = str(source).encode("utf-8")
    for name, (scale, destination) in SIMMER_FITS.items():
        pot = load(source_path)
        if not pot:
            raise ValueError(f"Could not load {source}.")
        target = output / f"{name}Simmer.nif"
        try:
            for parent, children in SIMMER_CHILDREN:
                set_children(pot, parent, (c_int * len(children))(*children), len(children))

            pot_node = read_node(pot, 3)
            pot_node.controller = NO_BLOCK
            transform = pot_node.transform
            transform.translation[:] = [
                (value - origin) * scale + position
                for value, origin, position in zip(transform.translation, POT_ORIGIN, destination)
            ]
            transform.scale *= scale

            surface = read_node(pot, 55)
            surface.controller = NO_BLOCK
            surface.collision = NO_BLOCK

            if set_block(pot, 3, byref(pot_node)) or set_block(pot, 55, byref(surface)):
                raise ValueError(f"Could not fit {name} to its simmer effect.")
            if save(pot, str(target).encode("utf-8")):
                raise OSError(f"Could not save {target}.")
        finally:
            destroy(pot)


def write_ingredient_carrier(library, output):
    create = bind(library, "createNif", [c_char_p, c_char_p, c_char_p], c_void_p)
    destroy = bind(library, "destroy", [c_void_p], None)
    get_root = bind(library, "getRoot", [c_void_p], c_void_p)
    set_flags = bind(library, "setNodeFlags", [c_void_p, c_int], None)
    set_string_extra_data = bind(library, "setStringExtraData", [c_void_p, c_void_p, c_char_p, c_char_p], None)
    add_node = bind(library, "addNode", [c_void_p, c_char_p, POINTER(Transform), c_void_p], c_void_p)
    save = bind(library, "saveNif", [c_void_p, c_char_p], c_int)

    carrier = create(b"SKYRIMSE", b"BSFadeNode", b"ICIngredientDropCarrier")
    if not carrier:
        raise ValueError("Could not create the ingredient carrier.")
    try:
        root = get_root(carrier)
        set_flags(root, 14)
        set_string_extra_data(carrier, root, b"Prn", b"AnimObjectA")

        transform = Transform()
        for axis in range(3):
            transform.rotation[axis][axis] = 1.0
        transform.scale = 1.0
        if not add_node(carrier, b"ICIngredientAttach", byref(transform), root):
            raise ValueError("Could not add the ingredient attachment node.")
        if save(carrier, str(output).encode("utf-8")) != 0:
            raise OSError(f"Could not save {output}.")
    finally:
        destroy(carrier)

def write_mesh_assets(output, nifly_dll, nifly_sharp_dll):
    if sha256(nifly_dll.read_bytes()).hexdigest() != NIFLY_HASH:
        raise ValueError(f"{nifly_dll} must match PyNifly 30.3.0's NiflyDLL.dll.")
    if sha256(nifly_sharp_dll.read_bytes()).hexdigest() != NIFLY_SHARP_HASH:
        raise ValueError(f"{nifly_sharp_dll} must match NiflySharp 1.1.0 for .NET 8.")

    library = CDLL(str(nifly_dll.resolve()))
    sources = load_archive_members(skyrim_data_dir() / "Skyrim - Meshes0.bsa", MESH_HASHES)
    with TemporaryDirectory() as directory:
        staging = Path(directory)
        for name, data in sources.items():
            (staging / name.rsplit(b"\\", 1)[-1].decode("ascii")).write_bytes(data)

        write_fitted_simmers(library, staging / "smallcookingpot.nif", staging)
        meshes = staging / "meshes"
        run(
            [
                "pwsh", "-NoProfile", "-File", str(Path(__file__).with_name("cookware_meshes.ps1")),
                "-NiflySharp", str(nifly_sharp_dll.resolve()),
                "-SourceDirectory", str(staging),
                "-OutputDirectory", str(meshes / "ImmersiveCooking"),
            ],
            check=True,
        )

        carrier = meshes / "AnimObjects/ImmersiveCooking/IngredientDropCarrier.nif"
        carrier.parent.mkdir(parents=True)
        write_ingredient_carrier(library, carrier)
        copytree(meshes, output, dirs_exist_ok=True)
