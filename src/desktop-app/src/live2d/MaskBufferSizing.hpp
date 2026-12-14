#pragma once

#include <algorithm>
#include <set>
#include <utility>
#include <vector>

// Cubism's single mask atlas supports 36 distinct clipping contexts. With
// multiple atlases the SDK allocates up to 32 contexts per atlas.
inline int maskBufferCount(int drawableCount, const int* counts, const int* const* masks)
{
    std::set<std::vector<int>> uniqueMasks;
    for (int i = 0; i < drawableCount; ++i)
    {
        if (counts[i] <= 0) continue;
        std::vector<int> mask(masks[i], masks[i] + counts[i]);
        std::sort(mask.begin(), mask.end());
        uniqueMasks.insert(std::move(mask));
    }
    const auto count = uniqueMasks.size();
    return count <= 36 ? 1 : static_cast<int>((count + 31) / 32);
}
