#pragma once
#include <cstddef>
#include <string>
#include <string_view>

namespace ch {
enum class Harm2Status { unchanged, repaired, skipped };
struct Harm2Repair {
    Harm2Status status = Harm2Status::unchanged;
    std::size_t phrases = 0;
    std::size_t harm2_notes = 0;
    std::size_t harm3_notes = 0;
    std::string message;
    // Populated only for a validated repair. The input is never modified.
    std::string midi;
};
Harm2Repair repair_harm2_phrases(std::string_view midi);
}
