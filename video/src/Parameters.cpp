#include "mbox/video/Parameters.h"

#include <algorithm>
#include <cmath>

namespace mbox::video
{

Values completed (const std::vector<Parameter>& parameters, const Values& given)
{
    Values values;
    values.reserve (parameters.size());
    for (std::size_t i = 0; i < parameters.size(); ++i)
    {
        const auto& p = parameters[i];
        float v = i < given.size() && std::isfinite (given[i]) ? given[i] : p.usual;
        if (p.whole)
            v = std::round (v);
        values.push_back (std::clamp (v, p.low, p.high));
    }
    return values;
}

} // namespace mbox::video
