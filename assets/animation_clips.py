from copy import deepcopy
from json import loads
from pathlib import Path

from hand_motion import CARRIER_BONE, FLIGHT_FRAME_RATE, author_hand_clips
from hand_motion_inputs import load_hand_motion_inputs


FLIGHT_TRAVEL_FRAMES = 19


def author_flight_clips(close_drop, palm_position, release_frame, codec):
    carrier = close_drop.tracks[CARRIER_BONE]
    end_frame = release_frame + FLIGHT_TRAVEL_FRAMES
    start_x, start_y, _ = carrier.translations[release_frame]
    progress = [frame / FLIGHT_TRAVEL_FRAMES for frame in range(FLIGHT_TRAVEL_FRAMES + 1)]

    def single_bone_clip(track, duration, frame_duration):
        return codec.AnimationData(
            duration=duration, num_frames=len(track.translations), num_tracks=1, num_blocks=1,
            frame_duration=frame_duration, rot_quant=2, original_skeleton_name=close_drop.original_skeleton_name,
            blend_hint=0, bone_names=[""], track_to_bone_indices=[CARRIER_BONE], tracks=[track],
        )

    aligned = {}
    for letter, (landing_x, landing_y) in zip("ABC", ((-256, -256), (768, -256), (-256, 768))):
        track = deepcopy(carrier)
        samples = track.translations
        for frame in range(release_frame, len(samples)):
            t = min(1.0, (frame - release_frame) / FLIGHT_TRAVEL_FRAMES)
            samples[frame] = [start_x + (landing_x - start_x) * t, start_y + (landing_y - start_y) * t, samples[frame][2]]
        clip = single_bone_clip(track, close_drop.duration, close_drop.frame_duration)
        decoded_track = codec.decode(codec.encode(clip)).tracks[0]

        track = codec.TrackData()
        track.translations = decoded_track.translations[release_frame:end_frame + 1]
        track.rotations = decoded_track.rotations[release_frame:end_frame + 1]
        track.scales = decoded_track.scales[release_frame:end_frame + 1]
        clip = single_bone_clip(track, FLIGHT_TRAVEL_FRAMES / FLIGHT_FRAME_RATE, 1 / FLIGHT_FRAME_RATE)
        clip = codec.decode(codec.encode(clip))
        samples = clip.tracks[0].translations
        offset_x, offset_y = (palm_position[i] - samples[0][i] for i in (0, 1))
        end_z = samples[-1][2]
        clip.tracks[0].translations = [
            [x + offset_x * (1 - t), y + offset_y * (1 - t), palm_position[2] + (end_z - palm_position[2]) * t ** 2]
            for (x, y, _), t in zip(samples, progress)
        ]
        aligned[letter] = codec.decode(codec.encode(clip))

    origin = aligned["A"].tracks[0].translations
    hold_frames = FLIGHT_FRAME_RATE // 2 - FLIGHT_TRAVEL_FRAMES
    result = {}
    for letter, landing_z in zip("ABCD", (-128, -128, -128, 512)):
        clip = deepcopy(aligned.get(letter, aligned["A"]))
        track = clip.tracks[0]
        track.translations = [
            [base[0] + 2 * (point[0] - base[0]), base[1] + 2 * (point[1] - base[1]),
             base[2] + (landing_z - origin[-1][2]) * t]
            for base, point, t in zip(origin, track.translations, progress)
        ]
        clip = codec.decode(codec.encode(clip))
        track = clip.tracks[0]
        for samples in (track.translations, track.rotations, track.scales):
            samples.extend([samples[-1]] * hold_frames)
        clip.num_frames = len(track.translations)
        clip.duration = (clip.num_frames - 1) / FLIGHT_FRAME_RATE
        result[f"IngredientFlight{letter}"] = codec.encode(clip)
    return result


def write_animation_clips(output):
    keyframes = loads(Path(__file__).with_name("hand_motion_keys.json").read_text(encoding="utf-8"))
    skeleton, idle_clips, codec = load_hand_motion_inputs()
    hands, close_drop, palm_position = author_hand_clips(keyframes, skeleton, idle_clips, codec)
    release_frame = round(keyframes["CloseDrop"]["release"] * FLIGHT_FRAME_RATE)
    flights = author_flight_clips(close_drop, palm_position, release_frame, codec)
    output.mkdir(parents=True, exist_ok=True)
    for name, clip in (hands | flights).items():
        (output / f"{name}.hkx").write_bytes(clip)
