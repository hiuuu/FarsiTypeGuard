#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>

namespace {

struct IconImage {
    int size = 0;
    std::vector<uint8_t> dib;
};

void PutU16(std::vector<uint8_t>& out, uint16_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

void PutU32(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

IconImage RenderBadgeIcon(int size) {
    IconImage img;
    img.size = size;

    const int xorBytes = size * size * 4;
    const int andStride = ((size + 31) / 32) * 4;
    const int andBytes = andStride * size;

    std::vector<uint8_t>& buf = img.dib;
    buf.reserve(40 + xorBytes + andBytes);

    // BITMAPINFOHEADER (40 bytes)
    PutU32(buf, 40);
    PutU32(buf, static_cast<uint32_t>(size));
    PutU32(buf, static_cast<uint32_t>(size * 2)); // XOR + AND masks
    PutU16(buf, 1);
    PutU16(buf, 32);
    PutU32(buf, 0); // BI_RGB
    PutU32(buf, static_cast<uint32_t>(xorBytes + andBytes));
    PutU32(buf, 0);
    PutU32(buf, 0);
    PutU32(buf, 0);
    PutU32(buf, 0);

    // Pixel data bottom-up BGRA
    std::vector<uint32_t> pixels(static_cast<size_t>(size) * size, 0x00000000u);
    const float radius = size * 0.24f;
    const float cx = (size - 1) * 0.5f;
    const float cy = (size - 1) * 0.5f;
    const float half = (size - 2) * 0.5f;

    auto sdRoundedBox = [&](float px, float py) -> float {
        const float dx = std::abs(px - cx) - (half - radius);
        const float dy = std::abs(py - cy) - (half - radius);
        const float ox = dx > 0.0f ? dx : 0.0f;
        const float oy = dy > 0.0f ? dy : 0.0f;
        const float outside = std::sqrt(ox * ox + oy * oy);
        const float inside = (dx > dy ? dx : dy);
        return outside + (inside < 0.0f ? inside : 0.0f) - radius;
    };

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float d = sdRoundedBox(static_cast<float>(x), static_cast<float>(y));
            if (d <= 0.7f) {
                float cov = 1.0f;
                if (d > -0.7f) {
                    cov = (0.7f - d) / 1.4f;
                }
                const uint8_t alpha = static_cast<uint8_t>(cov * 255.0f + 0.5f);
                // Gradient emerald (#10B981 -> #059669)
                const float t = static_cast<float>(y) / static_cast<float>(size);
                const uint8_t r = static_cast<uint8_t>(16 * (1.0f - t) + 5 * t);
                const uint8_t g = static_cast<uint8_t>(185 * (1.0f - t) + 150 * t);
                const uint8_t b = static_cast<uint8_t>(129 * (1.0f - t) + 105 * t);
                pixels[static_cast<size_t>(y) * size + x] =
                    (static_cast<uint32_t>(alpha) << 24) |
                    (static_cast<uint32_t>(r) << 16) |
                    (static_cast<uint32_t>(g) << 8) |
                    static_cast<uint32_t>(b);
            }
        }
    }

    // Minimal crisp geometric 'F' + shield accent in white inside the badge
    auto setWhite = [&](int x, int y) {
        if (x >= 0 && x < size && y >= 0 && y < size) {
            pixels[static_cast<size_t>(y) * size + x] = 0xFFFFFFFFu;
        }
    };

    const int left = size * 28 / 100;
    const int top = size * 25 / 100;
    const int bot = size * 75 / 100;
    const int stroke = size >= 32 ? 3 : 2;

    // Vertical stem of F
    for (int y = top; y <= bot; ++y) {
        for (int dx = 0; dx < stroke; ++dx) setWhite(left + dx, y);
    }
    // Top bar of F
    for (int x = left; x <= size * 68 / 100; ++x) {
        for (int dy = 0; dy < stroke; ++dy) setWhite(x, top + dy);
    }
    // Mid bar of F
    const int midY = (top + bot) / 2 - stroke / 2;
    for (int x = left; x <= size * 60 / 100; ++x) {
        for (int dy = 0; dy < stroke; ++dy) setWhite(x, midY + dy);
    }
    // Right accent dot (representing Persian dot/diacritic)
    const int dotX = size * 70 / 100;
    const int dotY = size * 65 / 100;
    for (int dy = 0; dy < stroke; ++dy) {
        for (int dx = 0; dx < stroke; ++dx) setWhite(dotX + dx, dotY + dy);
    }

    // Write XOR bitmap bottom-up
    for (int y = size - 1; y >= 0; --y) {
        for (int x = 0; x < size; ++x) {
            PutU32(buf, pixels[static_cast<size_t>(y) * size + x]);
        }
    }

    // Write AND mask (0 = use alpha channel)
    buf.resize(buf.size() + static_cast<size_t>(andBytes), 0x00);
    return img;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: gen_icon <output.ico>\n";
        return 1;
    }

    std::vector<IconImage> images;
    images.push_back(RenderBadgeIcon(16));
    images.push_back(RenderBadgeIcon(32));
    images.push_back(RenderBadgeIcon(48));

    std::vector<uint8_t> ico;
    PutU16(ico, 0); // Reserved
    PutU16(ico, 1); // Type 1 = ICO
    PutU16(ico, static_cast<uint16_t>(images.size()));

    uint32_t offset = 6 + static_cast<uint32_t>(images.size()) * 16;
    for (const auto& img : images) {
        ico.push_back(static_cast<uint8_t>(img.size >= 256 ? 0 : img.size));
        ico.push_back(static_cast<uint8_t>(img.size >= 256 ? 0 : img.size));
        ico.push_back(0); // Color count
        ico.push_back(0); // Reserved
        PutU16(ico, 1);   // Planes
        PutU16(ico, 32);  // BitCount
        PutU32(ico, static_cast<uint32_t>(img.dib.size()));
        PutU32(ico, offset);
        offset += static_cast<uint32_t>(img.dib.size());
    }

    for (const auto& img : images) {
        ico.insert(ico.end(), img.dib.begin(), img.dib.end());
    }

    std::ofstream out(argv[1], std::ios::binary | std::ios::trunc);
    if (!out) {
        std::cerr << "Failed to open output file: " << argv[1] << "\n";
        return 1;
    }
    out.write(reinterpret_cast<const char*>(ico.data()), static_cast<std::streamsize>(ico.size()));
    return out.good() ? 0 : 1;
}
