import struct
from argparse import ArgumentParser
from json import loads
from pathlib import Path
from subprocess import CalledProcessError
from xml.etree import ElementTree as ET

from animation_clips import FLIGHT_DURATION_FRAMES, FLIGHT_TRAVEL_FRAMES, write_animation_clips
from hand_motion import CARRIER_BONE, FLIGHT_FRAME_RATE, LEFT_ARM_BONES
from hand_motion_inputs import PYNIFLY_REVISION
from mesh_assets import write_mesh_assets


SIGNATURES = {
    "hkbBehaviorGraphData": "0x95aca5d",
    "hkbBehaviorGraphStringData": "0xc713064e",
    "hkbBlenderGenerator": "0x22df7147",
    "hkbBlenderGeneratorChild": "0xe2b384b0",
    "hkbBoneWeightArray": "0xcd902b77",
    "hkbCharacterStringData": "0x655b42bc",
    "hkbClipGenerator": "0x333b85b9",
    "hkbClipTriggerArray": "0x59c23a0f",
    "hkbExpressionCondition": "0x1c3c1045",
    "hkbStateMachine": "0x816c1dcb",
    "hkbStateMachineEventPropertyArray": "0xb07b4388",
    "hkbStateMachineStateInfo": "0x0ed7f9d0",
    "hkbStateMachineTransitionInfoArray": "0xe397b11e",
    "hkbStringEventPayload": "0xed04256a",
    "hkbVariableBindingSet": "0x338ad4ff",
    "hkbVariableValueSet": "0x27812d8d",
}
FLIGHT_CLIPS = (
    ("A", 91, 0.5),
    ("B", 92, 0.125),
    ("C", 93, 0.125),
    ("D", 137, 0.25),
)
SKELETON_BONES = 99
TAKE_DRAW_FRAME = 9


def ref(node_id):
    return f"#icport${node_id}" if isinstance(node_id, int) else node_id


def event_id(name):
    return f"$eventID[{name}]$"


def clip_path(clip):
    return f"Animations\\ImmersiveCooking\\{clip}.hkx"


def add_fields(parent, fields):
    for name, value in fields.items():
        if isinstance(value, ET.Element) and value.tag == "hkparam":
            parent.append(value)
            continue

        parameter = ET.SubElement(parent, "hkparam", name=name)
        if isinstance(value, ET.Element):
            parameter.append(value)
        elif isinstance(value, (tuple, list)):
            parameter.set("numelements", str(len(value)))
            parameter.extend(value)
        else:
            parameter.text = str(value)
    return parent


def obj(**fields):
    return add_fields(ET.Element("hkobject"), fields)


def node(node_id, kind, **fields):
    return add_fields(
        ET.Element("hkobject", {"name": ref(node_id), "class": kind, "signature": SIGNATURES[kind]}),
        fields,
    )


def references(name, node_ids):
    parameter = ET.Element("hkparam", name=name, numelements=str(len(node_ids)))
    parameter.text = " ".join(map(ref, node_ids))
    return parameter


def write_node(output, data):
    output.mkdir(parents=True, exist_ok=True)
    ET.indent(data, space="\t")
    (output / f"{data.get('name')}.txt").write_text(
        ET.tostring(data, encoding="unicode") + "\n", encoding="utf-8", newline="\n"
    )


def clip_node(node_id, label, clip, *, triggers="null", speed="1.000000", crop_end="0.000000"):
    return node(
        node_id, "hkbClipGenerator", variableBindingSet="null", userData=0, name=label,
        animationName=clip_path(clip), triggers=ref(triggers), cropStartAmountLocalTime="0.000000",
        cropEndAmountLocalTime=crop_end, startTime="0.000000", playbackSpeed=speed,
        enforcedDuration="0.000000", userControlledTimeFraction="0.000000", animationBindingIndex=-1,
        mode="MODE_SINGLE_PLAY", flags=0,
    )


def blend_child(node_id, generator, mask, *, binding="null", weight="1.000000", world_weight="0.000000"):
    return node(
        node_id, "hkbBlenderGeneratorChild", variableBindingSet=ref(binding), generator=ref(generator),
        boneWeights=ref(mask), weight=weight, worldFromModelWeight=world_weight,
    )


def blend_node(node_id, label, children):
    return node(
        node_id, "hkbBlenderGenerator", variableBindingSet="null", userData=0, name=label,
        referencePoseWeightThreshold="0.000000", blendParameter="1.000000", minCyclicBlendParameter="0.000000",
        maxCyclicBlendParameter="1.000000", indexOfSyncMasterChild=-1, flags=0, subtractLastChild="false",
        children=references("children", children),
    )


def state_node(node_id, label, state_id, generator, *, enters="null", exits="null", transitions="null"):
    return node(
        node_id, "hkbStateMachineStateInfo", variableBindingSet="null", listeners=[],
        enterNotifyEvents=ref(enters), exitNotifyEvents=ref(exits), transitions=ref(transitions),
        generator=ref(generator), name=label, stateId=state_id, probability="1.000000", enable="true",
    )


def transition_row(event, target, *, effect="null", condition="null", from_nested=0, to_nested=0,
                   priority=0, flags="FLAG_DISABLE_CONDITION"):
    interval = {
        "enterEventId": -1, "exitEventId": -1, "enterTime": "0.000000", "exitTime": "0.000000",
    }
    return obj(
        triggerInterval=obj(**interval), initiateInterval=obj(**interval),
        transition=ref(effect), condition=ref(condition), eventId=event_id(event), toStateId=target,
        fromNestedStateId=from_nested, toNestedStateId=to_nested, priority=priority, flags=flags,
    )


def bone_mask(node_id, bones):
    weights = ET.Element("hkparam", name="boneWeights", numelements=str(SKELETON_BONES))
    weights.text = " ".join(str(int(bone in bones)) for bone in range(SKELETON_BONES))
    return node(node_id, "hkbBoneWeightArray", variableBindingSet="null", boneWeights=weights)


def clip_trigger(event, time, *, relative_to_end=False):
    return obj(
        localTime=time, event=obj(id=event_id(event), payload="null"),
        relativeToEndOfClip=str(relative_to_end).lower(), acyclic="false", isAnnotation="false",
    )


def write_gesture(output, motion, trigger_id, state_id, carrier_layer, launch_frame, hide, *, catch_frame=None):
    taking = motion == "Take"
    animation = "CloseDrop" if taking else motion
    playback = "-1.000000" if taking else "1.000000"
    label = f"ICPortable{motion}"
    triggers = [clip_trigger("ICPortableCarrierRelease", f"{launch_frame / FLIGHT_FRAME_RATE:.9f}")]
    if catch_frame is not None:
        triggers.append(clip_trigger("ICPortableCarrierCatch", f"{catch_frame / FLIGHT_FRAME_RATE:.9f}"))
    triggers.extend((
        clip_trigger("AnimObjectUnequip", hide),
        clip_trigger("IdleStop", "0.000000", relative_to_end=not taking),
    ))
    write_node(output, node(trigger_id, "hkbClipTriggerArray", triggers=triggers))
    write_node(output, clip_node(trigger_id + 1, label, animation, triggers=trigger_id, speed=playback))
    write_node(output, blend_child(trigger_id + 2, trigger_id + 1, 3))
    write_node(output, blend_node(trigger_id + 3, label + "Blend", (trigger_id + 2, 5, carrier_layer)))
    write_node(output, state_node(
        trigger_id + 4, label, state_id, trigger_id + 3, enters="null" if taking else 2, exits="#5153",
    ))


def write_motion_nodes(output, close_drop_duration, close_drop_release_frame, toss_release_frame):
    write_node(output, node(1, "hkbStringEventPayload", data="ICIngredientDropCarrier"))
    write_node(output, node(2, "hkbStateMachineEventPropertyArray", events=[
        obj(id=event_id(event), payload=ref(1)) for event in ("AnimObjLoad", "AnimObjDraw")
    ]))
    write_node(output, bone_mask(3, LEFT_ARM_BONES))
    write_node(output, bone_mask(4, set(range(SKELETON_BONES)) - LEFT_ARM_BONES - {CARRIER_BONE}))
    write_node(output, blend_child(5, "#4944", 4, world_weight="1.000000"))
    write_gesture(output, "CloseDrop", 26, 40000, 120, close_drop_release_frame, "0.85")
    write_gesture(output, "UnderhandToss", 60, 40001, 127, toss_release_frame, "1.05")
    close_drop_duration_frames = close_drop_duration * FLIGHT_FRAME_RATE
    take_flight_speed = FLIGHT_DURATION_FRAMES / (close_drop_duration_frames - close_drop_release_frame)
    take_draw_frame = close_drop_duration_frames - TAKE_DRAW_FRAME / take_flight_speed
    write_gesture(output, "Take", 85, 40002, 136, take_draw_frame, "0.000000", catch_frame=close_drop_release_frame)
    write_node(output, bone_mask(90, {CARRIER_BONE}))

    for letter, binding_id, _ in FLIGHT_CLIPS:
        blend_weight = obj(
            memberPath="weight", variableIndex=f"$variableID[ICCarrierWeight{letter}]$",
            bitIndex=-1, bindingType="BINDING_TYPE_VARIABLE",
        )
        write_node(output, node(
            binding_id, "hkbVariableBindingSet", bindings=[blend_weight], indexOfBindingToEnable=-1,
        ))
    for index in (0, 1):
        write_node(output, node(94 + index, "hkbExpressionCondition", expression=f"bICPortableToss == {index}"))

    for motion, clip_ids, speed, crop_end, blend_id, blend_name in (
        ("CloseDrop", (96, 98, 100, 138), 1, "0.000000", 116, "CloseDropIngredientFlight"),
        ("UnderhandToss", (102, 104, 106, 140), FLIGHT_TRAVEL_FRAMES / 28, "0.000000", 122, "UnderhandTossIngredientFlight"),
        ("Take", (108, 110, 112, 142), -take_flight_speed, "0.000000", 129, "TakeHiddenIngredientFlight"),
        ("TakeVisible", (144, 146, 148, 150), -take_flight_speed, f"{TAKE_DRAW_FRAME / FLIGHT_FRAME_RATE:.9f}", 128, "TakeVisibleIngredientFlight"),
    ):
        for (letter, binding_id, weight), node_id in zip(FLIGHT_CLIPS, clip_ids):
            clip = f"IngredientFlight{letter}"
            write_node(output, clip_node(
                node_id, motion + clip, clip, speed=f"{speed:.9f}", crop_end=crop_end,
            ))
            write_node(output, blend_child(node_id + 1, node_id, 90, binding=binding_id, weight=str(weight)))
        write_node(output, blend_node(blend_id, blend_name, tuple(node_id + 1 for node_id in clip_ids)))


def patch_array(name, original_count, *entries):
    array = ET.Element("hkparam", name=name, numelements=str(original_count))
    array.append(ET.Comment(" MOD_CODE ~icport~ OPEN "))
    array.extend(entries)
    array.append(ET.Comment(" CLOSE "))
    return array


def write_stock_patch(output):
    events = (
        "ICPortableDrop",
        "ICPortableTake",
        "ICPortableCarrierRelease",
        "ICPortableCarrierCatch",
    )
    variables = (
        ("ICPotX", "REAL", 0.0),
        ("ICPotY", "REAL", 0.0),
        ("ICPotZ", "REAL", 0.0),
        ("bICPortableToss", "BOOL", 0),
        ("bICPortableFlightPending", "BOOL", 0),
        *((f"ICCarrierWeight{letter}", "REAL", weight) for letter, _, weight in FLIGHT_CLIPS),
    )

    def strings(values):
        for value in values:
            item = ET.Element("hkcstring")
            item.text = value
            yield item

    def variable_value(value):
        if isinstance(value, float):
            value = struct.unpack("<I", struct.pack("<f", value))[0]
        return obj(value=value)

    (output / "info.ini").write_text(
        "name=Immersive Cooking Animations\nauthor=Quantumyilmaz\n"
        "site=https://github.com/QTR-Modding/ImmersiveCooking\n",
        encoding="utf-8",
        newline="\n",
    )

    for section, node_id, event_count, variable_count in (
        ("0_master", 106, 1217, 230),
        ("mt_behavior", 83, 931, 67),
    ):
        directory = output / section
        write_node(directory, node(
            f"#{node_id:04d}", "hkbBehaviorGraphStringData",
            eventNames=patch_array("eventNames", event_count, *strings(events)),
            variableNames=patch_array("variableNames", variable_count, *strings(name for name, _, _ in variables)),
        ))
        write_node(directory, node(
            f"#{node_id + 1:04d}", "hkbVariableValueSet",
            wordVariableValues=patch_array(
                "wordVariableValues", variable_count, *(variable_value(value) for _, _, value in variables)
            ),
        ))
        write_node(directory, node(
            f"#{node_id + 2:04d}", "hkbBehaviorGraphData",
            variableInfos=patch_array(
                "variableInfos", variable_count,
                *(obj(role=obj(role="ROLE_DEFAULT", flags="FLAG_NONE"), type=f"VARIABLE_TYPE_{kind}")
                  for _, kind, _ in variables),
            ),
            eventInfos=patch_array("eventInfos", event_count, *(obj(flags=0) for _ in events)),
        ))

    clips = ("CloseDrop", "UnderhandToss", *(f"IngredientFlight{letter}" for letter, _, _ in FLIGHT_CLIPS))
    for section in ("defaultmale", "defaultfemale"):
        write_node(output / section, node(
            "#0029", "hkbCharacterStringData",
            animationNames=patch_array("animationNames", 1656, *strings(clip_path(clip) for clip in clips)),
        ))

    movement = output / "mt_behavior"
    entry_flags = "FLAG_TO_NESTED_STATE_ID_IS_VALID|FLAG_IS_LOCAL_WILDCARD"
    entries = (
        transition_row(
            "ICPortableDrop", 15, effect="#0944", condition=ref(94), to_nested=40000, flags=entry_flags
        ),
        transition_row(
            "ICPortableDrop", 15, effect="#0944", condition=ref(95), to_nested=40001, flags=entry_flags
        ),
        transition_row(
            "ICPortableTake", 15, effect="#0940", to_nested=40002, flags=entry_flags + "|FLAG_DISABLE_CONDITION"
        ),
    )
    write_node(movement, node(
        "#4069", "hkbStateMachineTransitionInfoArray",
        transitions=patch_array("transitions", 36, *entries),
    ))

    states = patch_array("states", 55)
    states[0].tail = "\n" + " ".join(ref(index) for index in (30, 64, 89)) + "\n"
    write_node(movement, node("#4090", "hkbStateMachine", states=states))

    take_exit = transition_row(
        "IdleStop", 0, effect="#0212", from_nested=40002, priority=1,
        flags="FLAG_FROM_NESTED_STATE_ID_IS_VALID|FLAG_DISABLE_CONDITION",
    )
    write_node(movement, node(
        "#4409", "hkbStateMachineTransitionInfoArray",
        transitions=patch_array("transitions", 1, take_exit),
    ))


def food_state_machine(identifier, label, states):
    return node(
        identifier,
        "hkbStateMachine",
        variableBindingSet="null",
        userData=0,
        name=label,
        eventToSendWhenStateOrTransitionChanges=obj(id=-1, payload="null"),
        startStateChooser="null",
        startStateId=0,
        returnToPreviousStateEventId=-1,
        randomTransitionEventId=-1,
        transitionToNextHigherStateEventId=-1,
        transitionToNextLowerStateEventId=-1,
        syncVariableIndex=-1,
        wrapAroundStateId="false",
        maxSimultaneousTransitions=32,
        startStateMode="START_STATE_MODE_DEFAULT",
        selfTransitionMode="SELF_TRANSITION_MODE_NO_TRANSITION",
        states=references("states", states),
        wildcardTransitions="null",
    )


def write_food_states(output, caught_clip_crop_end):
    release = "ICPortableCarrierRelease"
    catch = "ICPortableCarrierCatch"
    for identifier, row in (
        (114, transition_row(release, 1)),
        (123, transition_row(release, 1, effect="#0940")),
        (131, transition_row(catch, 2)),
    ):
        write_node(output, node(identifier, "hkbStateMachineTransitionInfoArray", transitions=[row]))

    write_node(output, clip_node(115, "CloseDropHeldIngredient", "CloseDrop"))
    write_node(output, state_node(117, "CloseDropHeldIngredient", 0, 115, transitions=114))
    write_node(output, state_node(118, "CloseDropIngredientFlight", 1, 116))
    write_node(output, food_state_machine(119, "CloseDropIngredient", (117, 118)))
    write_node(output, blend_child(120, 119, 90))

    write_node(output, clip_node(121, "UnderhandTossHeldIngredient", "UnderhandToss"))
    write_node(output, state_node(124, "UnderhandTossHeldIngredient", 0, 121, transitions=123))
    write_node(output, state_node(125, "UnderhandTossIngredientFlight", 1, 122))
    write_node(output, food_state_machine(126, "UnderhandTossIngredient", (124, 125)))
    write_node(output, blend_child(127, 126, 90))

    write_node(output, state_node(130, "TakeHiddenIngredientFlight", 0, 129, transitions=114))
    write_node(output, state_node(132, "TakeVisibleIngredientFlight", 1, 128, enters=2, transitions=131))
    write_node(output, clip_node(
        133, "TakeCaughtIngredient", "CloseDrop", speed="-1.000000", crop_end=f"{caught_clip_crop_end:.6f}",
    ))
    write_node(output, state_node(134, "TakeCaughtIngredient", 2, 133))
    write_node(output, food_state_machine(135, "TakeIngredient", (130, 132, 134)))
    write_node(output, blend_child(136, 135, 90))


def main():
    parser = ArgumentParser(
        description="Generate the Immersive Cooking behavior patch and animation clips.",
        epilog=f"Set PYNIFLY_ROOT to a PyNifly checkout at {PYNIFLY_REVISION}. Set SKYRIM_DATA_DIR to the Skyrim Data folder when the game is not found automatically.",
    )
    parser.add_argument("--output", type=Path, required=True, help="Data directory for the generated files")
    parser.add_argument(
        "--meshes", nargs=2, type=Path, metavar=("NIFLY_DLL", "NIFLY_SHARP_DLL"),
        help="Also generate the NIF meshes using PowerShell 7, PyNifly 30.3.0's NiflyDLL.dll, and NiflySharp 1.1.0.",
    )
    args = parser.parse_args()
    data_directory = args.output
    output = data_directory / "Nemesis_Engine" / "mod" / "icport"
    if output.exists() and (not output.is_dir() or any(output.iterdir())):
        parser.error(f"The patch directory must be new or empty: {output}")

    try:
        keyframes = loads(Path(__file__).with_name("hand_motion_keys.json").read_text(encoding="utf-8"))
        write_animation_clips(data_directory / "meshes/actors/character/animations/ImmersiveCooking", keyframes)
        if args.meshes:
            write_mesh_assets(data_directory / "meshes", *args.meshes)
    except (CalledProcessError, OSError, ValueError) as error:
        parser.error(str(error))

    output.mkdir(parents=True, exist_ok=True)
    write_stock_patch(output)
    movement = output / "mt_behavior"
    close_drop = keyframes["CloseDrop"]
    close_drop_release_frame = round(close_drop["release"] * FLIGHT_FRAME_RATE)
    toss_release_frame = round(keyframes["UnderhandToss"]["release"] * FLIGHT_FRAME_RATE)
    write_motion_nodes(movement, close_drop["duration"], close_drop_release_frame, toss_release_frame)
    write_food_states(movement, close_drop["duration"] - close_drop_release_frame / FLIGHT_FRAME_RATE)
    assets = "behavior patch, six animation clips, and 17 NIF meshes" if args.meshes else "behavior patch and six animation clips"
    print(f"Generated the Immersive Cooking {assets} in {data_directory}")


if __name__ == "__main__":
    main()
