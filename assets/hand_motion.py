from copy import deepcopy
from math import acos, cos, radians, sin, sqrt
from statistics import mean


FLIGHT_FRAME_RATE = 60
CARRIER_BONE = 33
LEFT_ARM = (28, 29, 38)
RIGHT_ARM = (31, 32, 39)
LEFT_ARM_BONES = {27, 28, 29, 38, 40, 42, 44, 47, 52, 53, 54, 55, *range(67, 82)}
CARRIER_LANDINGS = {"CloseDrop": (0.85, -40), "UnderhandToss": (1.05, -45)}
TOSS_WINDUP = (
    (0, (0, 0, 0)),
    (8, (-1, -11, 5)),
    (15, (-2, -22, 8)),
    (20, (-2, -20, 5)),
    (26, (-1, -14, 2)),
    (30, (0, -6, 0.3)),
    (33, (0, 0, 0)),
)
TOSS_FOLLOW_THROUGH = (
    (33, (0, 0, 0)),
    (38, (-1, 2, 9)),
    (43, (-2, 3, 16)),
    (49, (-1, 2, 15)),
    (55, (0, 1, 8)),
    (63, (0, 0, 0)),
)


def add(a, b):
    return [x + y for x, y in zip(a, b)]


def subtract(a, b):
    return [x - y for x, y in zip(a, b)]


def scale(vector, amount):
    return [value * amount for value in vector]


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def length(vector):
    return sqrt(dot(vector, vector))


def unit(vector):
    return scale(vector, 1 / length(vector))


def cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def conjugate(rotation):
    x, y, z, w = rotation
    return [-x, -y, -z, w]


def multiply(a, b):
    x, y, z, w = a
    xx, yy, zz, ww = b
    return [
        w * xx + x * ww + y * zz - z * yy,
        w * yy - x * zz + y * ww + z * xx,
        w * zz + x * yy - y * xx + z * ww,
        w * ww - x * xx - y * yy - z * zz,
    ]


def rotate(rotation, vector):
    return multiply(multiply(rotation, [*vector, 0]), conjugate(rotation))[:3]


def axis_rotation(axis, degrees):
    half_angle = radians(degrees) / 2
    return [*scale(unit(axis), sin(half_angle)), cos(half_angle)]


def from_to(start, end):
    start, end = unit(start), unit(end)
    cosine = max(-1, min(1, dot(start, end)))
    if cosine < -0.999999:
        axis = cross(start, [1, 0, 0] if abs(start[0]) < 0.8 else [0, 1, 0])
        return [*unit(axis), 0]
    return unit([*cross(start, end), 1 + cosine])


def slerp(start, end, fraction):
    cosine = dot(start, end)
    if cosine < 0:
        end, cosine = scale(end, -1), -cosine
    if cosine > 0.9995:
        return unit(add(scale(start, 1 - fraction), scale(end, fraction)))
    angle = acos(max(-1, min(1, cosine)))
    return add(scale(start, sin((1 - fraction) * angle) / sin(angle)),
               scale(end, sin(fraction * angle) / sin(angle)))


def world_pose(parents, translations, rotations):
    positions = []
    orientations = []
    for bone, parent in enumerate(parents):
        if parent < 0:
            positions.append(translations[bone])
            orientations.append(rotations[bone])
        else:
            positions.append(add(positions[parent], rotate(orientations[parent], translations[bone])))
            orientations.append(unit(multiply(orientations[parent], rotations[bone])))
    return positions, orientations


def set_world_rotation(bone, desired, parents, translations, rotations):
    _, orientations = world_pose(parents, translations, rotations)
    parent = parents[bone]
    rotations[bone] = unit(multiply(conjugate(orientations[parent]), desired)) if parent >= 0 else unit(desired)


def solve_arm(skeleton, bones, target, pole, wrist, translations, rotations):
    upper, elbow, hand = bones
    parents = skeleton.parents
    points, orientations = world_pose(parents, translations, rotations)
    shoulder = points[upper]
    first, second = (length(skeleton.reference_pose[bone].translation) for bone in (elbow, hand))
    distance = max(abs(first - second) + 0.05, min(first + second - 0.05, length(subtract(target, shoulder))))
    direction = unit(subtract(target, shoulder))
    target = add(shoulder, scale(direction, distance))
    along = (first * first - second * second + distance * distance) / (2 * distance)
    perpendicular = subtract(subtract(pole, shoulder), scale(direction, dot(subtract(pole, shoulder), direction)))
    bend = unit(perpendicular)
    elbow_target = add(add(shoulder, scale(direction, along)), scale(bend, sqrt(max(0, first * first - along * along))))
    desired = multiply(from_to(subtract(points[elbow], shoulder), subtract(elbow_target, shoulder)), orientations[upper])
    set_world_rotation(upper, desired, parents, translations, rotations)
    points, orientations = world_pose(parents, translations, rotations)
    desired = multiply(from_to(subtract(points[hand], points[elbow]), subtract(target, points[elbow])), orientations[elbow])
    set_world_rotation(elbow, desired, parents, translations, rotations)
    set_world_rotation(hand, wrist, parents, translations, rotations)


def key_interval(keys, time):
    return next((index for index in range(len(keys) - 1) if time <= keys[index + 1]["time"]), len(keys) - 2)


def interpolate(keys, time, field):
    index = key_interval(keys, time)
    left, right = keys[index:index + 2]
    duration = right["time"] - left["time"]
    fraction = max(0, min(1, (time - left["time"]) / duration))
    start, end = left[field], right[field]
    vector = isinstance(start, list)
    start, end = (start, end) if vector else ([start], [end])
    previous, following = keys[max(0, index - 1)], keys[min(len(keys) - 1, index + 2)]
    before = previous[field] if vector else [previous[field]]
    after = following[field] if vector else [following[field]]
    result = []
    for axis, (a, b) in enumerate(zip(start, end)):
        start_velocity = 0 if index == 0 else (b - before[axis]) / (right["time"] - previous["time"])
        end_velocity = 0 if index + 1 == len(keys) - 1 else (after[axis] - a) / (following["time"] - left["time"])
        result.append(
            (2 * fraction**3 - 3 * fraction * fraction + 1) * a
            + (fraction**3 - 2 * fraction * fraction + fraction) * duration * start_velocity
            + (-2 * fraction**3 + 3 * fraction * fraction) * b
            + (fraction**3 - fraction * fraction) * duration * end_velocity
        )
    return result if vector else result[0]


def wrist_rotation(keys, time, neutral):
    index = key_interval(keys, time)
    left, right = keys[index:index + 2]
    fraction = max(0, min(1, (time - left["time"]) / (right["time"] - left["time"])))
    start, end = (
        neutral if key["wrist"] == "neutral" else axis_rotation([1, 0, 0], key["wrist"])
        for key in (left, right)
    )
    return slerp(start, end, fraction * fraction * (3 - 2 * fraction))


def author_gesture(definition, skeleton, codec):
    keys = definition["keys"]
    release_frame = round(definition["release"] * FLIGHT_FRAME_RATE)
    frame_count = round(definition["duration"] * FLIGHT_FRAME_RATE) + 1
    rest_positions = [pose.translation for pose in skeleton.reference_pose]
    rest_rotations = [unit(pose.rotation) for pose in skeleton.reference_pose]
    _, rest_orientations = world_pose(skeleton.parents, rest_positions, rest_rotations)
    bone_count = len(rest_positions)
    clip = codec.AnimationData(
        duration=definition["duration"], num_frames=frame_count, num_tracks=bone_count,
        num_blocks=1, frame_duration=1 / FLIGHT_FRAME_RATE, rot_quant=2,
        original_skeleton_name="NPC Root [Root]", bone_names=[""] * bone_count,
        tracks=[codec.TrackData() for _ in rest_positions],
    )
    for frame in range(frame_count):
        time = frame / FLIGHT_FRAME_RATE
        translations = [value[:] for value in rest_positions]
        rotations = [value[:] for value in rest_rotations]
        lean = interpolate(keys, time, "lean")
        yaw = interpolate(keys, time, "yaw")
        spine = multiply(multiply(axis_rotation([0, 0, 1], yaw), axis_rotation([1, 0, 0], -lean)), rest_orientations[24])
        set_world_rotation(24, spine, skeleton.parents, translations, rotations)
        _, orientations = world_pose(skeleton.parents, translations, rotations)
        clavicle = multiply(axis_rotation([0, 0, 1], -min(5, max(0, lean))), orientations[27])
        set_world_rotation(27, clavicle, skeleton.parents, translations, rotations)
        hand = LEFT_ARM[-1]
        wrist = wrist_rotation(keys, time, rest_orientations[hand])
        solve_arm(skeleton, LEFT_ARM, interpolate(keys, time, "hand"), [-27, -5, 85], wrist, translations, rotations)
        if frame == 0:
            solve_arm(skeleton, RIGHT_ARM, [21, 3, 72], [29, -5, 86], rest_orientations[39], translations, rotations)

        grip = max(0, min(1, interpolate(keys, time, "grip")))
        for finger in range(4):
            for joint, angle in enumerate((30 * grip - 8, 41 * grip - 6, 14 * grip - 6)):
                bone = 70 + finger * 3 + joint
                rotations[bone] = unit(multiply(rest_rotations[bone], axis_rotation([1, 0, 0], angle)))
        thumb = multiply(axis_rotation([1, 0, 0], 30 * grip - 10), axis_rotation([0, 1, 0], 12 - 22 * grip))
        rotations[67] = unit(multiply(rest_rotations[67], thumb))
        rotations[68] = unit(multiply(rest_rotations[68], axis_rotation([1, 0, 0], 24 * grip - 4)))
        rotations[69] = unit(multiply(rest_rotations[69], axis_rotation([1, 0, 0], 16 * grip - 4)))

        if frame <= release_frame:
            positions, orientations = world_pose(skeleton.parents, translations, rotations)
            carrier_position = add(positions[hand], rotate(orientations[hand], [0, -2, 5]))
            carrier_rotation = orientations[hand]
        translations[CARRIER_BONE], rotations[CARRIER_BONE] = carrier_position[:], carrier_rotation[:]
        for track, translation, rotation in zip(clip.tracks, translations, rotations):
            track.translations.append(translation)
            track.rotations.append(rotation)
            track.scales.append([1, 1, 1])
    return clip


def place_carrier(clip, release_time, endpoint_time, vertical_displacement):
    fps = (clip.num_frames - 1) / clip.duration
    release_frame = round(release_time * fps)
    positions = clip.tracks[CARRIER_BONE].translations
    release = positions[release_frame]
    velocity = scale(subtract(release, positions[release_frame - 1]), fps)
    flight_duration = endpoint_time - release_time
    gravity = 2 * (velocity[2] * flight_duration - vertical_displacement) / flight_duration**2
    for frame in range(release_frame + 1, clip.num_frames):
        time = min(frame / fps, endpoint_time) - release_time
        positions[frame] = [
            release[0] + velocity[0] * time,
            release[1] + velocity[1] * time,
            release[2] + velocity[2] * time - gravity * time * time / 2,
        ]


def neutralize_right_arm(clip, skeleton):
    for bone in RIGHT_ARM[:-1]:
        track = clip.tracks[bone]
        track.rotations = [track.rotations[0][:] for _ in range(clip.num_frames)]
    hand = RIGHT_ARM[-1]
    rotation = skeleton.reference_pose[hand].rotation
    magnitude = length(rotation)
    neutral = [value / magnitude for value in rotation]
    clip.tracks[hand].rotations = [neutral[:] for _ in range(clip.num_frames)]


def frame_pose(clip, frame):
    return [track.translations[frame] for track in clip.tracks], [track.rotations[frame] for track in clip.tracks]


def strengthen_toss(clip, skeleton, release_frame):
    upper, forearm, hand = LEFT_ARM
    for offsets in (TOSS_WINDUP, TOSS_FOLLOW_THROUGH):
        keys = [{"time": frame, "offset": list(offset)} for frame, offset in offsets]
        for frame in range(offsets[0][0] + 1, offsets[-1][0]):
            translations, rotations = frame_pose(clip, frame)
            positions, orientations = world_pose(skeleton.parents, translations, rotations)
            target = add(positions[hand], interpolate(keys, frame, "offset"))
            shoulder = positions[upper]
            direction = from_to(subtract(positions[hand], shoulder), subtract(target, shoulder))
            pole = add(shoulder, rotate(direction, subtract(positions[forearm], shoulder)))
            solve_arm(skeleton, LEFT_ARM, target, pole, orientations[hand], translations, rotations)
            for bone in LEFT_ARM:
                clip.tracks[bone].rotations[frame] = rotations[bone]
            if frame < release_frame:
                updated, _ = world_pose(skeleton.parents, translations, rotations)
                delta = rotate(conjugate(orientations[0]), subtract(updated[hand], positions[hand]))
                clip.tracks[CARRIER_BONE].translations[frame] = add(translations[CARRIER_BONE], delta)


def palm_position(clip, frame, hand_chain, idle_poses):
    translations, rotations = frame_pose(clip, frame)
    parents = range(-1, len(hand_chain) - 1)
    samples = []
    for idle_positions, idle_rotations in idle_poses:
        positions, orientations = world_pose(
            parents,
            [(translations if bone in LEFT_ARM_BONES else idle_positions)[bone] for bone in hand_chain],
            [(rotations if bone in LEFT_ARM_BONES else idle_rotations)[bone] for bone in hand_chain],
        )
        grip = add(positions[-1], rotate(orientations[-1], [0, -6, 7]))
        samples.append(rotate(conjugate(orientations[0]), subtract(grip, positions[0])))
    return [mean(axis) for axis in zip(*samples)]


def align_carrier_to_palm(clip, hand_chain, idle_poses, release_frame, tossing):
    positions = clip.tracks[CARRIER_BONE].translations
    original_release = positions[release_frame]
    for frame in range(release_frame + 1):
        positions[frame] = palm_position(clip, frame, hand_chain, idle_poses)

    if tossing:
        release_delta = subtract(positions[release_frame], original_release)
        for frame in range(release_frame + 1, clip.num_frames):
            weight = max(0.0, min(1.0, (release_frame + 6 - frame) / 3))
            positions[frame] = add(positions[frame], scale(release_delta, weight))


def author_hand_clips(definitions, skeleton, idle_clips, codec):
    hand_chain = []
    bone = LEFT_ARM[-1]
    while bone >= 0:
        hand_chain.append(bone)
        bone = skeleton.parents[bone]
    hand_chain.reverse()

    idle_poses = [frame_pose(clip, frame) for clip in idle_clips for frame in range(clip.num_frames)]
    output = {}
    for name, definition in definitions.items():
        release_time = definition["release"]
        release_frame = round(release_time * FLIGHT_FRAME_RATE)
        tossing = name == "UnderhandToss"

        clip = codec.decode(codec.encode(author_gesture(definition, skeleton, codec)))
        place_carrier(clip, release_time, *CARRIER_LANDINGS[name])
        clip = codec.decode(codec.encode(clip))
        neutralize_right_arm(clip, skeleton)
        clip = codec.decode(codec.encode(clip))
        if tossing:
            strengthen_toss(clip, skeleton, release_frame)
            clip = codec.decode(codec.encode(clip))
        if name == "CloseDrop":
            aimed_close_drop = clip
            clip = deepcopy(clip)
        align_carrier_to_palm(clip, hand_chain, idle_poses, release_frame, tossing)
        if name == "CloseDrop":
            common_grip = clip.tracks[CARRIER_BONE].translations[release_frame]
        output[name] = codec.encode(clip)
    return output, aimed_close_drop, common_grip
