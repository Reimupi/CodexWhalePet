#include "../src/live2d/MaskBufferSizing.hpp"
#include <vector>

int main()
{
    std::vector<int> ids(65), counts(65, 1);
    std::vector<const int*> masks;
    for (int i = 0; i < 65; ++i) { ids[i] = i; masks.push_back(&ids[i]); }
    if (maskBufferCount(0, counts.data(), masks.data()) != 1) return 1;
    if (maskBufferCount(36, counts.data(), masks.data()) != 1) return 2;
    if (maskBufferCount(37, counts.data(), masks.data()) != 2) return 3;
    if (maskBufferCount(49, counts.data(), masks.data()) != 2) return 4;
    if (maskBufferCount(65, counts.data(), masks.data()) != 3) return 5;
    int a[] = {1, 2}, b[] = {2, 1};
    int pairedCounts[] = {2, 2};
    const int* pairedMasks[] = {a, b};
    if (maskBufferCount(2, pairedCounts, pairedMasks) != 1) return 6;
}
