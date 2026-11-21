#pragma once

namespace Cooking {
    class PortableAnimation {
    public:
        static bool Available();
        static void PlayDrop(RE::TESObjectREFR* pot, const RE::TESBoundObject* item);
        static void PlayTake(RE::TESObjectREFR* pot, const RE::TESBoundObject* item);

    private:
        static void Play(RE::TESObjectREFR* pot, RE::FormID item, bool taking);
    };
}
