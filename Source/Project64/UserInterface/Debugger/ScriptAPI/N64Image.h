#pragma once

#include <cstdint>
#include <cstddef>
#include <vector>

enum N64ImageResult
{
    N64IMG_OK,
    N64IMG_DATA_SIZE_INCORRECT,
    N64IMG_INVALID_COLOR_INDEX,
    N64IMG_INCOMPATIBLE_COLOR,
    N64IMG_TOO_MANY_COLORS,
    N64IMG_PNG_HEADER_MISSING,
    N64IMG_PNG_OUT_OF_MEMORY,
    N64IMG_PNG_EXCEPTION,
    N64IMG_PNG_PARSER_FAILED
};

class CN64Image
{
public:
    static int ReadPNG(uint8_t * pngData, size_t pngSize, size_t * width, size_t * height, std::vector<uint8_t> & outRGBA32);
    static void WritePNG(uint8_t * rgba32, size_t width, size_t height, std::vector<uint8_t> & buffer);
};
