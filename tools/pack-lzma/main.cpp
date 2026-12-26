// pack-lzma <input> <output>: compresses a file with PocketLzma, the format
// that d2dx::DecompressLZMAToFile reads. The output is left untouched when it
// already holds the same bytes.
#define POCKETLZMA_LZMA_C_DEFINE
#include "pocketlzma.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

static std::vector<uint8_t> ReadAll(const char* path)
{
    std::ifstream in(path, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), {});
}

int main(int argc, char** argv)
{
    if (argc != 3)
    {
        std::fputs("usage: pack-lzma <input> <output>\n", stderr);
        return 1;
    }

    const std::vector<uint8_t> data = ReadAll(argv[1]);
    std::vector<uint8_t> packed;
    std::vector<uint8_t> check;
    plz::PocketLzma lzma;

    if (data.empty() ||
        lzma.compress(data, packed) != plz::StatusCode::Ok ||
        lzma.decompress(packed, check) != plz::StatusCode::Ok ||
        check != data)
    {
        std::fprintf(stderr, "pack-lzma: cannot compress %s\n", argv[1]);
        return 1;
    }

    if (ReadAll(argv[2]) != packed)
    {
        std::ofstream out(argv[2], std::ios::binary);
        out.write(reinterpret_cast<const char*>(packed.data()), packed.size());
        if (!out)
        {
            std::fprintf(stderr, "pack-lzma: cannot write %s\n", argv[2]);
            return 1;
        }
    }

    return 0;
}
