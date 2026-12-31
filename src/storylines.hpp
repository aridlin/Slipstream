#pragma once
#include "expedition.hpp"

namespace story {
inline const char *brief(int stage) {
    // One radio line per flight. The controls and changing counts are drawn
    // separately so these lines never contradict a saved or resumed run.
    static constexpr const char *lines[] = {"AURELIA / Take the Ytterbium west. Leave your unit to me.",
                                            "Ride the supply line west. That fuel buys you two rewinds.",
                                            "The drones found the convoy. They want the fuel intact.",
                                            "A beacon is broadcasting your old call sign on the next flight.",
                                            "Get inside the transport. Its beacon can save this moment.",

                                            "You made a second footprint in the air. Try that burst again.",
                                            "Lev found you on the manifest. DESTINY listed you as freight.",
                                            "COMMAND / We served together for years. Was any of it real?",
                                            "A voice on the radio finishes your sentence before you start.",
                                            "The second beacon is live. Someone's already used it today.",

                                            "The other voice is yours. It's six seconds ahead.",
                                            "You hear yourself miss a jump. Take a different line.",
                                            "Lev has two receipts for the same riveter. Both say Sova.",
                                            "Aurelia has a notebook full of your deaths.",
                                            "The handwriting is yours.",

                                            "The radio picks up a floorboard creaking in your room.",
                                            "AURELIA / You were supposed to stay asleep.",
                                            "Your unit has sealed the roads. The airlift is still running.",
                                            "Lev scratched a route into the underside of your launcher.",
                                            "Fourth beacon. Your other voice is barely a whisper.",

                                            "Command offers a clean record in exchange for the fuel.",
                                            "The offer plays again. This time they leave out 'clean.'",
                                            "SOVA / Those were my people. I meant every word of that oath.",
                                            "Five beacons on the route. One left to reach.",
                                            "Last beacon before the border. Get aboard and set the anchor.",

                                            "Five flights left. These two rewinds have to last.",
                                            "You can see the border lights through the gaps in the cloud.",
                                            "Your other voice comes back once. 'Send her back.'",
                                            "Lev is on the last supply flight. He waves you past.",
                                            "AURELIA / Last transport. Bring the Ytterbium. I'll be there."};
    static_assert(std::size(lines) == stages);
    return lines[std::clamp(stage, 1, stages) - 1];
}
inline const char *lev(int stage) {
    static constexpr const char *lines[] = {"'I sell parachutes. You seem optimistic.'",
                                            "'The drones don't pay. You do.'",
                                            "'You're early. Again.'",
                                            "'Freight goes in the back, Sova.'",
                                            "'You asked me that six seconds ago.'",
                                            "'I only charged you once. I checked.'",
                                            "'Keep the receipt. Both of them.'",
                                            "'You're getting good at second chances.'",
                                            "'West. That's what I heard too.'",
                                            "'I marked the route on the launcher.'",
                                            "'Never trust a deal over the radio.'",
                                            "'Good. I hated that channel.'",
                                            "'One last refill. Use it well.'",
                                            "'See those lights? That's your exit.'",
                                            "'Last stop, Sova. Make it count.'"};
    static_assert(std::size(lines) == stages / 2);
    return lines[(std::clamp(stage, 1, stages) - 1) / 2];
}
} // namespace story
