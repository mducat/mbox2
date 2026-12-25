#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace mbox::video
{

/** A number that the user can change: of a motif, or of an effect. */
struct Parameter
{
    const char* id;   // saved in projects: never change it
    const char* name; // UTF-8, French
    const char* tip;  // the same, one sentence
    float low, high, usual;
    bool whole = false;                        // whole numbers only
    std::vector<const char*> choices = {};     // names of the values low, low + 1...: a list rather than a slider
};

/** One number per parameter, in their order. Those missing at the end are the usual ones. */
using Values = std::vector<float>;

/** As many values as parameters, each within its range. */
Values completed (const std::vector<Parameter>&, const Values&);

} // namespace mbox::video
