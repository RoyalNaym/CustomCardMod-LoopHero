#include "mod_state.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace CustomCardMod {

namespace {

void WriteU32BE(uint8_t* dst, uint32_t v) {
    dst[0] = static_cast<uint8_t>((v >> 24) & 0xFFu);
    dst[1] = static_cast<uint8_t>((v >> 16) & 0xFFu);
    dst[2] = static_cast<uint8_t>((v >> 8) & 0xFFu);
    dst[3] = static_cast<uint8_t>(v & 0xFFu);
}

uint32_t ReadU32BE(const uint8_t* src) {
    return (static_cast<uint32_t>(src[0]) << 24) |
           (static_cast<uint32_t>(src[1]) << 16) |
           (static_cast<uint32_t>(src[2]) << 8)  |
           static_cast<uint32_t>(src[3]);
}

uint32_t PngCrc32(const uint8_t* data, size_t len) {
    static uint32_t table[256];
    static bool initialized = false;
    if (!initialized) {
        for (uint32_t n = 0; n < 256; ++n) {
            uint32_t c = n;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            }
            table[n] = c;
        }
        initialized = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        c = table[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
    }
    return c ^ 0xFFFFFFFFu;
}

void WritePngChunk(FILE* f, const char type[4], const uint8_t* data, size_t len) {
    uint8_t lenBuf[4];
    WriteU32BE(lenBuf, static_cast<uint32_t>(len));
    fwrite(lenBuf, 1, 4, f);
    fwrite(type, 1, 4, f);
    if (len > 0 && data) {
        fwrite(data, 1, len, f);
    }
    std::vector<uint8_t> crcInput(4 + len);
    memcpy(crcInput.data(), type, 4);
    if (len > 0 && data) {
        memcpy(crcInput.data() + 4, data, len);
    }
    uint8_t crcBuf[4];
    WriteU32BE(crcBuf, PngCrc32(crcInput.data(), crcInput.size()));
    fwrite(crcBuf, 1, 4, f);
}

// ---------------------------------------------------------------------------
// Minimal pure-C++ RFC 1950 (zlib) + RFC 1951 (DEFLATE) inflater
// ---------------------------------------------------------------------------
struct BitReader {
    const uint8_t* data = nullptr;
    size_t len = 0;
    size_t pos = 0;
    uint32_t buf = 0;
    int cnt = 0;

    bool Ensure(int n) {
        while (cnt < n) {
            if (pos >= len) return false;
            buf |= static_cast<uint32_t>(data[pos++]) << cnt;
            cnt += 8;
        }
        return true;
    }

    bool ReadBits(int n, uint32_t& out) {
        if (n == 0) {
            out = 0;
            return true;
        }
        if (!Ensure(n)) return false;
        out = buf & ((1u << n) - 1u);
        buf >>= n;
        cnt -= n;
        return true;
    }

    void AlignToByte() {
        int drop = cnt & 7;
        buf >>= drop;
        cnt -= drop;
    }

    bool ReadRawBytes(uint8_t* dst, size_t n) {
        AlignToByte();
        for (size_t i = 0; i < n; ++i) {
            if (cnt >= 8) {
                dst[i] = static_cast<uint8_t>(buf & 0xFFu);
                buf >>= 8;
                cnt -= 8;
            } else {
                if (pos >= len) return false;
                dst[i] = data[pos++];
            }
        }
        return true;
    }
};

struct HuffTree {
    static constexpr int MAX_BITS = 15;
    int counts[MAX_BITS + 1] = {};
    std::vector<int> symbols;

    bool Build(const int* lengths, int numSymbols) {
        memset(counts, 0, sizeof(counts));
        for (int i = 0; i < numSymbols; ++i) {
            int l = lengths[i];
            if (l < 0 || l > MAX_BITS) return false;
            counts[l]++;
        }
        if (counts[0] == numSymbols) {
            symbols.clear();
            return true;
        }
        int offsets[MAX_BITS + 1] = {};
        int left = 1;
        for (int len = 1; len <= MAX_BITS; ++len) {
            left <<= 1;
            left -= counts[len];
            if (left < 0) return false;
            offsets[len] = (len == 1) ? 0 : (offsets[len - 1] + counts[len - 1]);
        }
        int total = offsets[MAX_BITS] + counts[MAX_BITS];
        symbols.assign(static_cast<size_t>(total), 0);
        for (int sym = 0; sym < numSymbols; ++sym) {
            int l = lengths[sym];
            if (l != 0) {
                symbols[static_cast<size_t>(offsets[l]++)] = sym;
            }
        }
        return true;
    }

    bool Decode(BitReader& br, int& outSym) const {
        int code = 0;
        int first = 0;
        int index = 0;
        for (int len = 1; len <= MAX_BITS; ++len) {
            uint32_t bit = 0;
            if (!br.ReadBits(1, bit)) return false;
            code |= static_cast<int>(bit);
            int count = counts[len];
            if (code - count < first) {
                int pos = index + (code - first);
                if (pos < 0 || pos >= static_cast<int>(symbols.size())) return false;
                outSym = symbols[static_cast<size_t>(pos)];
                return true;
            }
            index += count;
            first = (first + count) << 1;
            code <<= 1;
        }
        return false;
    }
};

bool DecodeHuffmanBlock(BitReader& br, const HuffTree& litLenTree, const HuffTree& distTree,
                        std::vector<uint8_t>& out, size_t maxOut) {
    static const int kLenBase[29] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
        35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
    };
    static const int kLenExtra[29] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
    };
    static const int kDistBase[30] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
        257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
        8193, 12289, 16385, 24577
    };
    static const int kDistExtra[30] = {
        0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
    };

    while (true) {
        int sym = 0;
        if (!litLenTree.Decode(br, sym)) return false;
        if (sym < 0) return false;
        if (sym < 256) {
            if (out.size() >= maxOut) return false;
            out.push_back(static_cast<uint8_t>(sym));
        } else if (sym == 256) {
            return true;
        } else {
            int li = sym - 257;
            if (li < 0 || li >= 29) return false;
            uint32_t extra = 0;
            if (!br.ReadBits(kLenExtra[li], extra)) return false;
            int copyLen = kLenBase[li] + static_cast<int>(extra);

            int dsym = 0;
            if (!distTree.Decode(br, dsym)) return false;
            if (dsym < 0 || dsym >= 30) return false;
            uint32_t dextra = 0;
            if (!br.ReadBits(kDistExtra[dsym], dextra)) return false;
            size_t dist = static_cast<size_t>(kDistBase[dsym] + static_cast<int>(dextra));
            if (dist == 0 || dist > out.size()) return false;
            if (out.size() + static_cast<size_t>(copyLen) > maxOut) return false;

            for (int k = 0; k < copyLen; ++k) {
                out.push_back(out[out.size() - dist]);
            }
        }
    }
}

bool InflateZlib(const uint8_t* src, size_t srcLen, std::vector<uint8_t>& out, size_t maxOut) {
    out.clear();
    if (!src || srcLen < 6) return false;

    uint8_t cmf = src[0];
    uint8_t flg = src[1];
    if ((cmf & 0x0Fu) != 8u) return false; // deflate required
    if ((((static_cast<unsigned>(cmf) << 8) | flg) % 31u) != 0u) return false;

    size_t hdrLen = 2;
    if ((flg & 0x20u) != 0u) { // FDICT preset dictionary (unsupported, skip 4 bytes)
        if (srcLen < 10) return false;
        hdrLen += 4;
    }

    BitReader br;
    br.data = src + hdrLen;
    br.len  = srcLen - hdrLen;

    uint32_t bfinal = 0;
    do {
        uint32_t btype = 0;
        if (!br.ReadBits(1, bfinal)) return false;
        if (!br.ReadBits(2, btype)) return false;

        if (btype == 0) {
            uint8_t hdr[4] = {};
            if (!br.ReadRawBytes(hdr, 4)) return false;
            uint16_t ulen = static_cast<uint16_t>(hdr[0] | (hdr[1] << 8));
            uint16_t nlen = static_cast<uint16_t>(hdr[2] | (hdr[3] << 8));
            if (static_cast<uint16_t>(ulen ^ nlen) != 0xFFFFu) return false;
            if (out.size() + ulen > maxOut) return false;
            size_t oldSz = out.size();
            out.resize(oldSz + ulen);
            if (ulen > 0 && !br.ReadRawBytes(out.data() + oldSz, ulen)) return false;
        } else if (btype == 1) {
            int litLens[288];
            for (int i = 0; i <= 143; ++i) litLens[i] = 8;
            for (int i = 144; i <= 255; ++i) litLens[i] = 9;
            for (int i = 256; i <= 279; ++i) litLens[i] = 7;
            for (int i = 280; i <= 287; ++i) litLens[i] = 8;
            int distLens[32];
            for (int i = 0; i < 32; ++i) distLens[i] = 5;

            HuffTree litTree, distTree;
            if (!litTree.Build(litLens, 288) || !distTree.Build(distLens, 32)) return false;
            if (!DecodeHuffmanBlock(br, litTree, distTree, out, maxOut)) return false;
        } else if (btype == 2) {
            uint32_t hlitRaw = 0, hdistRaw = 0, hclenRaw = 0;
            if (!br.ReadBits(5, hlitRaw) || !br.ReadBits(5, hdistRaw) || !br.ReadBits(4, hclenRaw)) return false;
            int hlit  = static_cast<int>(hlitRaw) + 257;
            int hdist = static_cast<int>(hdistRaw) + 1;
            int hclen = static_cast<int>(hclenRaw) + 4;
            if (hlit > 286 || hdist > 30) return false;

            static const int kCodeOrder[19] = {
                16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
            };
            int clLens[19] = {};
            for (int i = 0; i < hclen; ++i) {
                uint32_t v = 0;
                if (!br.ReadBits(3, v)) return false;
                clLens[kCodeOrder[i]] = static_cast<int>(v);
            }
            HuffTree clTree;
            if (!clTree.Build(clLens, 19)) return false;

            int total = hlit + hdist;
            std::vector<int> allLens(static_cast<size_t>(total), 0);
            int idx = 0;
            while (idx < total) {
                int sym = 0;
                if (!clTree.Decode(br, sym)) return false;
                if (sym < 16) {
                    allLens[static_cast<size_t>(idx++)] = sym;
                } else if (sym == 16) {
                    if (idx == 0) return false;
                    uint32_t rep = 0;
                    if (!br.ReadBits(2, rep)) return false;
                    int count = 3 + static_cast<int>(rep);
                    int prev = allLens[static_cast<size_t>(idx - 1)];
                    if (idx + count > total) return false;
                    for (int k = 0; k < count; ++k) allLens[static_cast<size_t>(idx++)] = prev;
                } else if (sym == 17) {
                    uint32_t rep = 0;
                    if (!br.ReadBits(3, rep)) return false;
                    int count = 3 + static_cast<int>(rep);
                    if (idx + count > total) return false;
                    for (int k = 0; k < count; ++k) allLens[static_cast<size_t>(idx++)] = 0;
                } else if (sym == 18) {
                    uint32_t rep = 0;
                    if (!br.ReadBits(7, rep)) return false;
                    int count = 11 + static_cast<int>(rep);
                    if (idx + count > total) return false;
                    for (int k = 0; k < count; ++k) allLens[static_cast<size_t>(idx++)] = 0;
                } else {
                    return false;
                }
            }

            HuffTree litTree, distTree;
            if (!litTree.Build(allLens.data(), hlit) || !distTree.Build(allLens.data() + hlit, hdist)) {
                return false;
            }
            if (!DecodeHuffmanBlock(br, litTree, distTree, out, maxOut)) return false;
        } else {
            return false;
        }
    } while (!bfinal);

    return true;
}

uint8_t PaethPredictor(uint8_t a, uint8_t b, uint8_t c) {
    int p = static_cast<int>(a) + static_cast<int>(b) - static_cast<int>(c);
    int pa = p >= static_cast<int>(a) ? (p - static_cast<int>(a)) : (static_cast<int>(a) - p);
    int pb = p >= static_cast<int>(b) ? (p - static_cast<int>(b)) : (static_cast<int>(b) - p);
    int pc = p >= static_cast<int>(c) ? (p - static_cast<int>(c)) : (static_cast<int>(c) - p);
    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

} // namespace

bool WriteRgbaPngFile(const char* path, int w, int h, const uint8_t* rgba) {
    if (!path || w <= 0 || h <= 0 || !rgba) return false;

    const size_t stride = static_cast<size_t>(w) * 4u;
    const size_t rawLen = (stride + 1u) * static_cast<size_t>(h);
    std::vector<uint8_t> raw(rawLen);
    for (int y = 0; y < h; ++y) {
        size_t rowOut = static_cast<size_t>(y) * (stride + 1u);
        raw[rowOut] = 0; // filter type 0 (None)
        memcpy(raw.data() + rowOut + 1u, rgba + static_cast<size_t>(y) * stride, stride);
    }

    // Compute Adler-32 over raw scanlines
    uint32_t s1 = 1u;
    uint32_t s2 = 0u;
    constexpr uint32_t MOD_ADLER = 65521u;
    for (size_t i = 0; i < rawLen; ++i) {
        s1 += raw[i];
        if (s1 >= MOD_ADLER) s1 -= MOD_ADLER;
        s2 += s1;
        if (s2 >= MOD_ADLER) s2 -= MOD_ADLER;
    }
    uint32_t adler = (s2 << 16) | s1;

    // Wrap raw scanlines in zlib stored deflate blocks (max 65535 bytes per block)
    std::vector<uint8_t> zlib;
    zlib.reserve(rawLen + (rawLen / 65535u + 1u) * 5u + 6u);
    zlib.push_back(0x78); // CM=8 (deflate), CINFO=7 (32K window)
    zlib.push_back(0x01); // FCHECK valid, no dict, fastest compression

    size_t pos = 0;
    while (pos < rawLen || rawLen == 0) {
        size_t chunk = std::min<size_t>(65535u, rawLen - pos);
        bool isLast = (pos + chunk >= rawLen);
        uint16_t ulen = static_cast<uint16_t>(chunk);
        uint16_t nlen = static_cast<uint16_t>(~ulen);

        zlib.push_back(isLast ? 0x01 : 0x00);
        zlib.push_back(static_cast<uint8_t>(ulen & 0xFFu));
        zlib.push_back(static_cast<uint8_t>((ulen >> 8) & 0xFFu));
        zlib.push_back(static_cast<uint8_t>(nlen & 0xFFu));
        zlib.push_back(static_cast<uint8_t>((nlen >> 8) & 0xFFu));
        if (chunk > 0) {
            zlib.insert(zlib.end(), raw.begin() + static_cast<ptrdiff_t>(pos),
                        raw.begin() + static_cast<ptrdiff_t>(pos + chunk));
        }
        pos += chunk;
        if (isLast) break;
    }

    uint8_t adlerBuf[4];
    WriteU32BE(adlerBuf, adler);
    zlib.insert(zlib.end(), adlerBuf, adlerBuf + 4);

    FILE* f = fopen(path, "wb");
    if (!f) return false;

    const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    fwrite(sig, 1, 8, f);

    uint8_t ihdr[13];
    WriteU32BE(ihdr + 0, static_cast<uint32_t>(w));
    WriteU32BE(ihdr + 4, static_cast<uint32_t>(h));
    ihdr[8] = 8;  // bit depth
    ihdr[9] = 6;  // color type: RGBA
    ihdr[10] = 0; // compression
    ihdr[11] = 0; // filter
    ihdr[12] = 0; // interlace
    WritePngChunk(f, "IHDR", ihdr, sizeof(ihdr));
    WritePngChunk(f, "IDAT", zlib.data(), zlib.size());
    WritePngChunk(f, "IEND", nullptr, 0);

    bool ok = (ferror(f) == 0);
    fclose(f);
    return ok;
}

bool ReadPngDimensions(const char* path, int& outW, int& outH) {
    outW = 0;
    outH = 0;
    if (!path || !path[0]) return false;

    FILE* f = fopen(path, "rb");
    if (!f) return false;

    uint8_t header[24] = {};
    size_t got = fread(header, 1, sizeof(header), f);
    fclose(f);
    if (got < sizeof(header)) return false;

    static const uint8_t kPngSig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (memcmp(header, kPngSig, 8) != 0) return false;
    if (memcmp(header + 12, "IHDR", 4) != 0) return false;

    uint32_t w = ReadU32BE(header + 16);
    uint32_t h = ReadU32BE(header + 20);
    if (w == 0 || h == 0 || w > 16384 || h > 16384) return false;

    outW = static_cast<int>(w);
    outH = static_cast<int>(h);
    return true;
}

bool DecodePngToRgba(const char* path, int& outW, int& outH, std::vector<uint8_t>& outRgba) {
    outW = 0;
    outH = 0;
    outRgba.clear();
    if (!path || !path[0]) return false;

    FILE* f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long fileLen = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (fileLen < 33 || fileLen > 64 * 1024 * 1024) {
        fclose(f);
        return false;
    }
    std::vector<uint8_t> data(static_cast<size_t>(fileLen));
    size_t readBytes = fread(data.data(), 1, data.size(), f);
    fclose(f);
    if (readBytes != data.size()) return false;

    static const uint8_t kPngSig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (memcmp(data.data(), kPngSig, 8) != 0) return false;

    uint32_t width = 0, height = 0;
    uint8_t bitDepth = 0, colorType = 0, compression = 0, filterMethod = 0, interlace = 0;
    std::vector<uint8_t> palette;
    std::vector<uint8_t> trns;
    std::vector<uint8_t> idat;

    size_t pos = 8;
    while (pos + 8 <= data.size()) {
        uint32_t chunkLen = ReadU32BE(data.data() + pos);
        const char* ctype = reinterpret_cast<const char*>(data.data() + pos + 4);
        pos += 8;
        if (pos + chunkLen + 4 > data.size()) return false;
        const uint8_t* payload = data.data() + pos;
        pos += chunkLen + 4; // skip chunk CRC

        if (memcmp(ctype, "IHDR", 4) == 0) {
            if (chunkLen != 13) return false;
            width        = ReadU32BE(payload + 0);
            height       = ReadU32BE(payload + 4);
            bitDepth     = payload[8];
            colorType    = payload[9];
            compression  = payload[10];
            filterMethod = payload[11];
            interlace    = payload[12];
        } else if (memcmp(ctype, "PLTE", 4) == 0) {
            if ((chunkLen % 3) != 0) return false;
            palette.assign(payload, payload + chunkLen);
        } else if (memcmp(ctype, "tRNS", 4) == 0) {
            trns.assign(payload, payload + chunkLen);
        } else if (memcmp(ctype, "IDAT", 4) == 0) {
            idat.insert(idat.end(), payload, payload + chunkLen);
        } else if (memcmp(ctype, "IEND", 4) == 0) {
            break;
        }
    }

    if (width == 0 || height == 0 || width > 16384 || height > 16384) return false;
    if (compression != 0 || filterMethod != 0 || interlace != 0) return false;

    size_t bpp = 0;
    size_t stride = 0;
    if (colorType == 3) {
        if (bitDepth != 1 && bitDepth != 2 && bitDepth != 4 && bitDepth != 8) return false;
        if (palette.empty()) return false;
        bpp = 1;
        stride = (static_cast<size_t>(width) * bitDepth + 7u) / 8u;
    } else if (colorType == 0 || colorType == 2 || colorType == 4 || colorType == 6) {
        if (bitDepth != 8) return false;
        size_t channels = (colorType == 0) ? 1u : (colorType == 2) ? 3u : (colorType == 4) ? 2u : 4u;
        bpp = channels;
        stride = static_cast<size_t>(width) * bpp;
    } else {
        return false;
    }

    size_t expectedRaw = static_cast<size_t>(height) * (1u + stride);
    std::vector<uint8_t> raw;
    if (!InflateZlib(idat.data(), idat.size(), raw, expectedRaw + 64u)) return false;
    if (raw.size() < expectedRaw) return false;

    std::vector<uint8_t> unfilt(static_cast<size_t>(height) * stride, 0);
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t* srcRow = raw.data() + static_cast<size_t>(y) * (1u + stride);
        uint8_t ftype = srcRow[0];
        const uint8_t* scan = srcRow + 1u;
        uint8_t* dstRow = unfilt.data() + static_cast<size_t>(y) * stride;
        const uint8_t* prevRow = (y > 0) ? (unfilt.data() + static_cast<size_t>(y - 1) * stride) : nullptr;

        if (ftype == 0) {
            memcpy(dstRow, scan, stride);
        } else if (ftype == 1) {
            for (size_t i = 0; i < stride; ++i) {
                uint8_t left = (i >= bpp) ? dstRow[i - bpp] : 0;
                dstRow[i] = static_cast<uint8_t>(scan[i] + left);
            }
        } else if (ftype == 2) {
            for (size_t i = 0; i < stride; ++i) {
                uint8_t up = prevRow ? prevRow[i] : 0;
                dstRow[i] = static_cast<uint8_t>(scan[i] + up);
            }
        } else if (ftype == 3) {
            for (size_t i = 0; i < stride; ++i) {
                uint8_t left = (i >= bpp) ? dstRow[i - bpp] : 0;
                uint8_t up = prevRow ? prevRow[i] : 0;
                dstRow[i] = static_cast<uint8_t>(scan[i] + ((static_cast<int>(left) + static_cast<int>(up)) >> 1));
            }
        } else if (ftype == 4) {
            for (size_t i = 0; i < stride; ++i) {
                uint8_t left = (i >= bpp) ? dstRow[i - bpp] : 0;
                uint8_t up = prevRow ? prevRow[i] : 0;
                uint8_t upLeft = (prevRow && i >= bpp) ? prevRow[i - bpp] : 0;
                dstRow[i] = static_cast<uint8_t>(scan[i] + PaethPredictor(left, up, upLeft));
            }
        } else {
            return false;
        }
    }

    outW = static_cast<int>(width);
    outH = static_cast<int>(height);
    outRgba.assign(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u, 0);

    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t* srcRow = unfilt.data() + static_cast<size_t>(y) * stride;
        uint8_t* dstRow = outRgba.data() + static_cast<size_t>(y) * static_cast<size_t>(width) * 4u;

        if (colorType == 6) {
            memcpy(dstRow, srcRow, static_cast<size_t>(width) * 4u);
        } else if (colorType == 2) {
            bool hasTrns = (trns.size() >= 6);
            uint8_t tr = hasTrns ? trns[1] : 0;
            uint8_t tg = hasTrns ? trns[3] : 0;
            uint8_t tb = hasTrns ? trns[5] : 0;
            for (uint32_t x = 0; x < width; ++x) {
                uint8_t r = srcRow[x * 3 + 0];
                uint8_t g = srcRow[x * 3 + 1];
                uint8_t b = srcRow[x * 3 + 2];
                dstRow[x * 4 + 0] = r;
                dstRow[x * 4 + 1] = g;
                dstRow[x * 4 + 2] = b;
                dstRow[x * 4 + 3] = (hasTrns && r == tr && g == tg && b == tb) ? 0 : 255;
            }
        } else if (colorType == 4) {
            for (uint32_t x = 0; x < width; ++x) {
                uint8_t v = srcRow[x * 2 + 0];
                uint8_t a = srcRow[x * 2 + 1];
                dstRow[x * 4 + 0] = v;
                dstRow[x * 4 + 1] = v;
                dstRow[x * 4 + 2] = v;
                dstRow[x * 4 + 3] = a;
            }
        } else if (colorType == 0) {
            bool hasTrns = (trns.size() >= 2);
            uint8_t tv = hasTrns ? trns[1] : 0;
            for (uint32_t x = 0; x < width; ++x) {
                uint8_t v = srcRow[x];
                dstRow[x * 4 + 0] = v;
                dstRow[x * 4 + 1] = v;
                dstRow[x * 4 + 2] = v;
                dstRow[x * 4 + 3] = (hasTrns && v == tv) ? 0 : 255;
            }
        } else if (colorType == 3) {
            uint8_t mask = static_cast<uint8_t>((1u << bitDepth) - 1u);
            uint32_t perByte = 8u / bitDepth;
            size_t palCount = palette.size() / 3u;
            for (uint32_t x = 0; x < width; ++x) {
                uint8_t byteVal = srcRow[x / perByte];
                uint32_t shift = 8u - bitDepth * ((x % perByte) + 1u);
                size_t idx = (byteVal >> shift) & mask;
                if (idx >= palCount) return false;
                dstRow[x * 4 + 0] = palette[idx * 3 + 0];
                dstRow[x * 4 + 1] = palette[idx * 3 + 1];
                dstRow[x * 4 + 2] = palette[idx * 3 + 2];
                dstRow[x * 4 + 3] = (idx < trns.size()) ? trns[idx] : 255;
            }
        }
    }

    return true;
}

void MakeBuildAndGlowRgba(const std::vector<uint8_t>& rgba, int w, int h,
                          std::vector<uint8_t>& outBuild, std::vector<uint8_t>& outGlow) {
    const size_t pxCount = static_cast<size_t>(w) * static_cast<size_t>(h);
    outBuild.assign(pxCount * 4u, 0);
    outGlow.assign(pxCount * 4u, 0);

    for (size_t i = 0; i < pxCount; ++i) {
        size_t o = i * 4u;
        uint8_t r = rgba[o + 0];
        uint8_t g = rgba[o + 1];
        uint8_t b = rgba[o + 2];
        uint8_t a = rgba[o + 3];
        if (a == 0) continue;

        double lum = 0.299 * r + 0.587 * g + 0.114 * b;
        if (lum < 32.0) {
            outBuild[o + 0] = 0;
            outBuild[o + 1] = 0;
            outBuild[o + 2] = 0;
            outBuild[o + 3] = 255;

            outGlow[o + 0] = 0;
            outGlow[o + 1] = 0;
            outGlow[o + 2] = 0;
            outGlow[o + 3] = 255;
        } else if (lum < 170.0) {
            outBuild[o + 0] = 58;
            outBuild[o + 1] = 63;
            outBuild[o + 2] = 63;
            outBuild[o + 3] = 255;

            outGlow[o + 0] = 255;
            outGlow[o + 1] = 255;
            outGlow[o + 2] = 255;
            outGlow[o + 3] = 255;
        } else {
            outBuild[o + 0] = 104;
            outBuild[o + 1] = 111;
            outBuild[o + 2] = 111;
            outBuild[o + 3] = 255;

            outGlow[o + 0] = 255;
            outGlow[o + 1] = 255;
            outGlow[o + 2] = 255;
            outGlow[o + 3] = 255;
        }
    }
}

bool LiftRoadFrame0ToLand25x35(const std::vector<uint8_t>& roadRgba, int rw, int rh,
                               std::vector<uint8_t>& outLand) {
    if (rw < 25 || (rw % 6) != 0 || (rw / 6) != 25 || rh != 25) return false;
    if (roadRgba.size() < static_cast<size_t>(rw) * static_cast<size_t>(rh) * 4u) return false;

    outLand.assign(25u * 35u * 4u, 0);
    for (int y = 0; y < 25; ++y) {
        const uint8_t* srcRow = roadRgba.data() + static_cast<size_t>(y) * static_cast<size_t>(rw) * 4u;
        uint8_t* dstRow = outLand.data() + static_cast<size_t>(y + 10) * 25u * 4u;
        memcpy(dstRow, srcRow, 25u * 4u);
    }
    return true;
}

bool ExtractStripFrame0Rgba(const std::vector<uint8_t>& stripRgba, int stripW, int stripH,
                            int frameW, std::vector<uint8_t>& outFrame0) {
    outFrame0.clear();
    if (frameW <= 0 || stripW < frameW || stripH <= 0) return false;
    size_t needed = static_cast<size_t>(stripW) * static_cast<size_t>(stripH) * 4u;
    if (stripRgba.size() < needed) return false;

    size_t frameRowBytes = static_cast<size_t>(frameW) * 4u;
    size_t stripRowBytes = static_cast<size_t>(stripW) * 4u;
    outFrame0.assign(static_cast<size_t>(stripH) * frameRowBytes, 0);
    for (int y = 0; y < stripH; ++y) {
        const uint8_t* srcRow = stripRgba.data() + static_cast<size_t>(y) * stripRowBytes;
        uint8_t* dstRow = outFrame0.data() + static_cast<size_t>(y) * frameRowBytes;
        memcpy(dstRow, srcRow, frameRowBytes);
    }
    return true;
}

bool FitRgbaIntoCanvas(const std::vector<uint8_t>& srcRgba, int srcW, int srcH,
                       int dstW, int dstH, std::vector<uint8_t>& outRgba) {
    outRgba.clear();
    if (srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0) return false;
    size_t needed = static_cast<size_t>(srcW) * static_cast<size_t>(srcH) * 4u;
    if (srcRgba.size() < needed) return false;

    outRgba.assign(static_cast<size_t>(dstW) * static_cast<size_t>(dstH) * 4u, 0);

    int minX = srcW;
    int minY = srcH;
    int maxX = -1;
    int maxY = -1;
    for (int y = 0; y < srcH; ++y) {
        size_t rowOff = static_cast<size_t>(y) * static_cast<size_t>(srcW) * 4u;
        for (int x = 0; x < srcW; ++x) {
            uint8_t a = srcRgba[rowOff + static_cast<size_t>(x) * 4u + 3u];
            if (a > 0) {
                if (x < minX) minX = x;
                if (y < minY) minY = y;
                if (x > maxX) maxX = x;
                if (y > maxY) maxY = y;
            }
        }
    }

    if (maxX < minX || maxY < minY) {
        return true;
    }

    int cropW = maxX - minX + 1;
    int cropH = maxY - minY + 1;
    double scaleX = static_cast<double>(dstW) / static_cast<double>(cropW);
    double scaleY = static_cast<double>(dstH) / static_cast<double>(cropH);
    double scale = std::min(1.0, std::min(scaleX, scaleY));

    int tw = std::max(1, static_cast<int>(std::round(static_cast<double>(cropW) * scale)));
    int th = std::max(1, static_cast<int>(std::round(static_cast<double>(cropH) * scale)));
    if (tw > dstW) tw = dstW;
    if (th > dstH) th = dstH;

    int ox = (dstW - tw) / 2;
    int oy = (dstH - th) / 2;

    for (int dy = 0; dy < th; ++dy) {
        int sy = minY + std::min(cropH - 1, (dy * cropH) / th);
        size_t srcRow = static_cast<size_t>(sy) * static_cast<size_t>(srcW) * 4u;
        size_t dstRow = static_cast<size_t>(oy + dy) * static_cast<size_t>(dstW) * 4u;
        for (int dx = 0; dx < tw; ++dx) {
            int sx = minX + std::min(cropW - 1, (dx * cropW) / tw);
            size_t so = srcRow + static_cast<size_t>(sx) * 4u;
            size_t dof = dstRow + static_cast<size_t>(ox + dx) * 4u;
            outRgba[dof + 0] = srcRgba[so + 0];
            outRgba[dof + 1] = srcRgba[so + 1];
            outRgba[dof + 2] = srcRgba[so + 2];
            outRgba[dof + 3] = srcRgba[so + 3];
        }
    }
    return true;
}

void FlipRgbaHorizontal(std::vector<uint8_t>& rgba, int w, int h) {
    if (w <= 1 || h <= 0) return;
    size_t needed = static_cast<size_t>(w) * static_cast<size_t>(h) * 4u;
    if (rgba.size() < needed) return;
    for (int y = 0; y < h; ++y) {
        size_t row = static_cast<size_t>(y) * static_cast<size_t>(w) * 4u;
        for (int x = 0; x < w / 2; ++x) {
            size_t lo = row + static_cast<size_t>(x) * 4u;
            size_t hi = row + static_cast<size_t>(w - 1 - x) * 4u;
            for (size_t c = 0; c < 4u; ++c) {
                std::swap(rgba[lo + c], rgba[hi + c]);
            }
        }
    }
}

bool Crop1to1IntoCanvas(const std::vector<uint8_t>& srcRgba, int srcW, int srcH,
                        int dstW, int dstH, std::vector<uint8_t>& outRgba,
                        int cropOffsetX, int cropOffsetY) {
    outRgba.clear();
    if (srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0) return false;
    size_t needed = static_cast<size_t>(srcW) * static_cast<size_t>(srcH) * 4u;
    if (srcRgba.size() < needed) return false;

    std::vector<uint8_t> work(srcRgba.begin(), srcRgba.begin() + static_cast<ptrdiff_t>(needed));
    bool hasTransparent = false;
    for (size_t i = 3; i < needed; i += 4) {
        if (work[i] == 0) {
            hasTransparent = true;
            break;
        }
    }

    // If the sprite has an opaque black box background, flood-fill from edges so outlines/eyes stay intact.
    if (!hasTransparent && work[0] <= 4 && work[1] <= 4 && work[2] <= 4) {
        std::vector<uint8_t> visited(static_cast<size_t>(srcW) * static_cast<size_t>(srcH), 0);
        std::vector<int> queue;
        queue.reserve(static_cast<size_t>(srcW + srcH) * 2u);

        auto TryPush = [&](int x, int y) {
            if (x < 0 || x >= srcW || y < 0 || y >= srcH) return;
            size_t idx = static_cast<size_t>(y) * static_cast<size_t>(srcW) + static_cast<size_t>(x);
            if (visited[idx]) return;
            size_t po = idx * 4u;
            if (work[po + 0] <= 4 && work[po + 1] <= 4 && work[po + 2] <= 4) {
                visited[idx] = 1;
                work[po + 3] = 0;
                queue.push_back(static_cast<int>(idx));
            }
        };

        for (int x = 0; x < srcW; ++x) {
            TryPush(x, 0);
            TryPush(x, srcH - 1);
        }
        for (int y = 0; y < srcH; ++y) {
            TryPush(0, y);
            TryPush(srcW - 1, y);
        }

        size_t head = 0;
        while (head < queue.size()) {
            int cur = queue[head++];
            int cx = cur % srcW;
            int cy = cur / srcW;
            TryPush(cx - 1, cy);
            TryPush(cx + 1, cy);
            TryPush(cx, cy - 1);
            TryPush(cx, cy + 1);
        }
    }

    int minX = srcW;
    int minY = srcH;
    int maxX = -1;
    int maxY = -1;
    for (int y = 0; y < srcH; ++y) {
        size_t rowOff = static_cast<size_t>(y) * static_cast<size_t>(srcW) * 4u;
        for (int x = 0; x < srcW; ++x) {
            if (work[rowOff + static_cast<size_t>(x) * 4u + 3u] > 0) {
                if (x < minX) minX = x;
                if (y < minY) minY = y;
                if (x > maxX) maxX = x;
                if (y > maxY) maxY = y;
            }
        }
    }

    outRgba.assign(static_cast<size_t>(dstW) * static_cast<size_t>(dstH) * 4u, 0);
    if (maxX < minX || maxY < minY) {
        return true;
    }

    int cropW = maxX - minX + 1;
    int cropH = maxY - minY + 1;

    int srcX0 = 0;
    int dstX0 = 0;
    int copyW = 0;
    if (cropW <= dstW) {
        srcX0 = minX;
        dstX0 = std::max(0, std::min(dstW - cropW, (dstW - cropW) / 2 - cropOffsetX));
        copyW = cropW;
    } else {
        srcX0 = std::max(0, std::min(srcW - dstW, minX + (cropW - dstW) / 2 + cropOffsetX));
        dstX0 = 0;
        copyW = dstW;
    }

    int srcY0 = 0;
    int dstY0 = 0;
    int copyH = 0;
    if (cropH <= dstH) {
        srcY0 = minY;
        int baseDstY0 = (dstH - cropH <= 2) ? ((dstH - cropH) / 2) : (dstH - cropH - 1);
        dstY0 = std::max(0, std::min(dstH - cropH, baseDstY0 - cropOffsetY));
        copyH = cropH;
    } else {
        // Top-align when taller than canvas so heads/faces are preserved at 1:1 scale
        srcY0 = std::max(0, std::min(srcH - dstH, minY + cropOffsetY));
        dstY0 = 0;
        copyH = dstH;
    }

    for (int dy = 0; dy < copyH; ++dy) {
        int sy = srcY0 + dy;
        if (sy < 0 || sy >= srcH) continue;
        size_t srcRow = static_cast<size_t>(sy) * static_cast<size_t>(srcW) * 4u;
        size_t dstRow = static_cast<size_t>(dstY0 + dy) * static_cast<size_t>(dstW) * 4u;
        for (int dx = 0; dx < copyW; ++dx) {
            int sx = srcX0 + dx;
            if (sx < 0 || sx >= srcW) continue;
            size_t so = srcRow + static_cast<size_t>(sx) * 4u;
            size_t dof = dstRow + static_cast<size_t>(dstX0 + dx) * 4u;
            outRgba[dof + 0] = work[so + 0];
            outRgba[dof + 1] = work[so + 1];
            outRgba[dof + 2] = work[so + 2];
            outRgba[dof + 3] = work[so + 3];
        }
    }
    return true;
}

std::string CreateTempPngPath(const char* tag) {
    static unsigned long s_Seq = 0;
    char tempDir[MAX_PATH] = {};
    DWORD len = GetTempPathA(MAX_PATH, tempDir);
    if (len == 0 || len >= MAX_PATH) {
        snprintf(tempDir, sizeof(tempDir), "%s\\", YYTK::g_ExeDir);
    }
    char out[MAX_PATH] = {};
    snprintf(out, sizeof(out), "%slh_cc_%lu_%lu_%s.png",
             tempDir,
             static_cast<unsigned long>(GetCurrentProcessId()),
             ++s_Seq,
             (tag && tag[0]) ? tag : "tmp");
    return std::string(out);
}

bool WriteTransparentTempPng(int w, int h, std::string& outPath) {
    outPath.clear();
    if (w <= 0 || h <= 0) return false;
    std::vector<uint8_t> rgba(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u, 0);
    char tag[32];
    snprintf(tag, sizeof(tag), "blank_%dx%d", w, h);
    std::string p = CreateTempPngPath(tag);
    if (!WriteRgbaPngFile(p.c_str(), w, h, rgba.data())) return false;
    outPath = std::move(p);
    return true;
}

} // namespace CustomCardMod
