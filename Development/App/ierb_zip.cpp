#include "ierb_zip.h"

#include <algorithm>
#include <cstring>

namespace ierb::zip {
namespace {

// The signatures of the records of a ZIP archive.
const uint32_t kEndOfCentralDirectory = 0x06054b50;
const uint32_t kCentralFileHeader = 0x02014b50;
const uint32_t kLocalFileHeader = 0x04034b50;

uint16_t ReadUInt16(const uint8_t* bytes) {
    return static_cast<uint16_t>(bytes[0] | (bytes[1] << 8));
}

uint32_t ReadUInt32(const uint8_t* bytes) {
    return static_cast<uint32_t>(bytes[0]) |
           (static_cast<uint32_t>(bytes[1]) << 8) |
           (static_cast<uint32_t>(bytes[2]) << 16) |
           (static_cast<uint32_t>(bytes[3]) << 24);
}

void SetError(std::wstring* error, const wchar_t* message) {
    if (error) *error = message;
}

// ---------------------------------------------------------------------------
// The deflate decoder
// ---------------------------------------------------------------------------

// The bit reader of a deflate stream.  The stream packs the bits into
// bytes, least significant bit first.
class BitReader {
public:
    BitReader(const uint8_t* data, size_t size) : data_(data), size_(size) {}

    // Reads the given number of bits.  The function returns -1 when the
    // stream ends too early.  A count of zero is allowed: some codes do not
    // carry extra bits.
    int Bits(int count) {
        if (count < 0 || count > 24) { failed_ = true; return -1; }
        if (count == 0) return 0;
        while (bit_count_ < count) {
            if (pos_ >= size_) { failed_ = true; return -1; }
            bit_buffer_ |= static_cast<uint32_t>(data_[pos_++]) << bit_count_;
            bit_count_ += 8;
        }
        const int value = static_cast<int>(bit_buffer_ & ((1u << count) - 1u));
        bit_buffer_ >>= count;
        bit_count_ -= count;
        return value;
    }

    // Drops the bits of the current byte.  A stored block starts at a byte
    // boundary.
    void Align() {
        bit_buffer_ = 0;
        bit_count_ = 0;
    }

    // Reads a whole byte.  The function is only used by a stored block, so
    // the stream has to be aligned.
    bool ReadByte(uint8_t* out) {
        if (pos_ >= size_) { failed_ = true; return false; }
        *out = data_[pos_++];
        return true;
    }

    bool failed() const { return failed_; }

private:
    const uint8_t* data_;
    size_t size_;
    size_t pos_ = 0;
    uint32_t bit_buffer_ = 0;
    int bit_count_ = 0;
    bool failed_ = false;
};

// A canonical Huffman table: the number of codes of every length and the
// symbols, sorted by code.
struct Huffman {
    std::vector<int> count;
    std::vector<int> symbol;
};

// Builds the table of the given code lengths.
//
// The function returns 0 for a complete code, a positive number for an
// incomplete code and a negative number for an over-subscribed code.
int BuildHuffman(const uint8_t* lengths, int count, Huffman* table) {
    table->count.assign(16, 0);
    table->symbol.assign(static_cast<size_t>(count), 0);
    for (int i = 0; i < count; ++i) {
        if (lengths[i] > 15) return -1;
        ++table->count[lengths[i]];
    }
    if (table->count[0] == count) return 0;

    // The code lengths have to describe a code that is not over-subscribed.
    int left = 1;
    for (int length = 1; length <= 15; ++length) {
        left <<= 1;
        left -= table->count[length];
        if (left < 0) return left;
    }

    // The offsets of the symbols of every length.
    int offsets[16] = {0};
    for (int length = 1; length < 15; ++length) {
        offsets[length + 1] = offsets[length] + table->count[length];
    }
    for (int i = 0; i < count; ++i) {
        if (lengths[i]) table->symbol[static_cast<size_t>(offsets[lengths[i]]++)] = i;
    }
    return left;
}

// Decodes one symbol of the table.  The function returns -1 when the stream
// does not hold a valid code.
int DecodeSymbol(BitReader* reader, const Huffman& table) {
    int code = 0;
    int first = 0;
    int index = 0;
    for (int length = 1; length <= 15; ++length) {
        const int bit = reader->Bits(1);
        if (bit < 0) return -1;
        code |= bit;
        const int count = table.count[length];
        if (code - count < first) {
            return table.symbol[static_cast<size_t>(index + (code - first))];
        }
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

// The lengths of the length codes and the number of extra bits of every
// length code.
const int kLengthBase[29] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51,
    59, 67, 83, 99, 115, 131, 163, 195, 227, 258
};
const int kLengthExtra[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4,
    4, 5, 5, 5, 5, 0
};
// The distances and the number of extra bits of every distance code.
const int kDistanceBase[30] = {
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385,
    513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
};
const int kDistanceExtra[30] = {
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10,
    10, 11, 11, 12, 12, 13, 13
};
// The order in which the code length codes are stored.
const int kCodeLengthOrder[19] = {
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
};

// Decodes the compressed blocks of a deflate stream.
bool DecodeBlocks(BitReader* reader, std::vector<uint8_t>* out, std::wstring* error) {
    Huffman length_code;
    Huffman distance_code;
    bool fixed_built = false;

    for (;;) {
        const int last = reader->Bits(1);
        if (last < 0) { SetError(error, L"The compressed stream is damaged."); return false; }
        const int type = reader->Bits(2);
        if (type < 0) { SetError(error, L"The compressed stream is damaged."); return false; }

        if (type == 0) {
            // A stored block: the length and its complement follow the
            // header, and the data starts at a byte boundary.
            reader->Align();
            const int low = reader->Bits(16);
            const int high = reader->Bits(16);
            if (low < 0 || high < 0) {
                SetError(error, L"The compressed stream ends too early.");
                return false;
            }
            const size_t length = static_cast<size_t>(low);
            if (static_cast<size_t>(high) != (length ^ 0xffffu)) {
                SetError(error, L"The compressed stream is damaged.");
                return false;
            }
            if (out->size() + length > kMaxEntrySize) {
                SetError(error, L"The compressed stream is too large.");
                return false;
            }
            for (size_t i = 0; i < length; ++i) {
                uint8_t byte = 0;
                if (!reader->ReadByte(&byte)) {
                    SetError(error, L"The compressed stream ends too early.");
                    return false;
                }
                out->push_back(byte);
            }
        } else if (type == 1 || type == 2) {
            if (type == 1) {
                // A fixed block: the tables are the same for every stream.
                if (!fixed_built) {
                    uint8_t lengths[288];
                    for (int i = 0; i < 144; ++i) lengths[i] = 8;
                    for (int i = 144; i < 256; ++i) lengths[i] = 9;
                    for (int i = 256; i < 280; ++i) lengths[i] = 7;
                    for (int i = 280; i < 288; ++i) lengths[i] = 8;
                    BuildHuffman(lengths, 288, &length_code);
                    uint8_t distances[30];
                    for (int i = 0; i < 30; ++i) distances[i] = 5;
                    BuildHuffman(distances, 30, &distance_code);
                    fixed_built = true;
                }
            } else {
                // A dynamic block: the tables are part of the stream.
                const int length_count = reader->Bits(5);
                const int distance_count = reader->Bits(5);
                const int code_count = reader->Bits(4);
                if (length_count < 0 || distance_count < 0 || code_count < 0) {
                    SetError(error, L"The compressed stream is damaged.");
                    return false;
                }
                const int literal_count = length_count + 257;
                const int total_distances = distance_count + 1;
                const int code_lengths_count = code_count + 4;
                if (literal_count > 286 || total_distances > 30) {
                    SetError(error, L"The compressed stream is damaged.");
                    return false;
                }

                uint8_t code_lengths[19] = {0};
                for (int i = 0; i < code_lengths_count; ++i) {
                    const int bits = reader->Bits(3);
                    if (bits < 0) {
                        SetError(error, L"The compressed stream ends too early.");
                        return false;
                    }
                    code_lengths[kCodeLengthOrder[i]] = static_cast<uint8_t>(bits);
                }
                Huffman code_length_code;
                if (BuildHuffman(code_lengths, 19, &code_length_code) != 0) {
                    SetError(error, L"The compressed stream is damaged.");
                    return false;
                }

                std::vector<uint8_t> lengths(static_cast<size_t>(literal_count + total_distances), 0);
                int index = 0;
                while (index < literal_count + total_distances) {
                    const int symbol = DecodeSymbol(reader, code_length_code);
                    if (symbol < 0) {
                        SetError(error, L"The compressed stream is damaged.");
                        return false;
                    }
                    if (symbol < 16) {
                        lengths[static_cast<size_t>(index++)] = static_cast<uint8_t>(symbol);
                        continue;
                    }
                    int repeat = 0;
                    uint8_t value = 0;
                    if (symbol == 16) {
                        if (index == 0) {
                            SetError(error, L"The compressed stream is damaged.");
                            return false;
                        }
                        value = lengths[static_cast<size_t>(index - 1)];
                        const int bits = reader->Bits(2);
                        if (bits < 0) {
                            SetError(error, L"The compressed stream ends too early.");
                            return false;
                        }
                        repeat = 3 + bits;
                    } else if (symbol == 17) {
                        const int bits = reader->Bits(3);
                        if (bits < 0) {
                            SetError(error, L"The compressed stream ends too early.");
                            return false;
                        }
                        repeat = 3 + bits;
                    } else {
                        const int bits = reader->Bits(7);
                        if (bits < 0) {
                            SetError(error, L"The compressed stream ends too early.");
                            return false;
                        }
                        repeat = 11 + bits;
                    }
                    if (index + repeat > literal_count + total_distances) {
                        SetError(error, L"The compressed stream is damaged.");
                        return false;
                    }
                    for (int i = 0; i < repeat; ++i) {
                        lengths[static_cast<size_t>(index++)] = value;
                    }
                }

                const int length_result = BuildHuffman(lengths.data(), literal_count, &length_code);
                if (length_result < 0 ||
                    (length_result > 0 && literal_count != length_code.count[0] + length_code.count[1])) {
                    SetError(error, L"The compressed stream is damaged.");
                    return false;
                }
                const int distance_result =
                    BuildHuffman(lengths.data() + literal_count, total_distances, &distance_code);
                if (distance_result < 0 ||
                    (distance_result > 0 &&
                     total_distances != distance_code.count[0] + distance_code.count[1])) {
                    SetError(error, L"The compressed stream is damaged.");
                    return false;
                }
            }

            // The compressed blocks themselves.
            for (;;) {
                const int symbol = DecodeSymbol(reader, length_code);
                if (symbol < 0) {
                    SetError(error, L"The compressed stream is damaged.");
                    return false;
                }
                if (symbol < 256) {
                    if (out->size() + 1 > kMaxEntrySize) {
                        SetError(error, L"The compressed stream is too large.");
                        return false;
                    }
                    out->push_back(static_cast<uint8_t>(symbol));
                    continue;
                }
                if (symbol == 256) break;  // the end of the block

                const int length_index = symbol - 257;
                if (length_index < 0 || length_index >= 29) {
                    SetError(error, L"The compressed stream is damaged.");
                    return false;
                }
                const int extra = reader->Bits(kLengthExtra[length_index]);
                if (extra < 0) {
                    SetError(error, L"The compressed stream ends too early.");
                    return false;
                }
                const size_t length = static_cast<size_t>(kLengthBase[length_index]) +
                                      static_cast<size_t>(extra);

                const int distance_symbol = DecodeSymbol(reader, distance_code);
                if (distance_symbol < 0 || distance_symbol >= 30) {
                    SetError(error, L"The compressed stream is damaged.");
                    return false;
                }
                const int distance_extra = reader->Bits(kDistanceExtra[distance_symbol]);
                if (distance_extra < 0) {
                    SetError(error, L"The compressed stream ends too early.");
                    return false;
                }
                const size_t distance = static_cast<size_t>(kDistanceBase[distance_symbol]) +
                                        static_cast<size_t>(distance_extra);
                if (distance > out->size()) {
                    SetError(error, L"The compressed stream is damaged.");
                    return false;
                }
                if (out->size() + length > kMaxEntrySize) {
                    SetError(error, L"The compressed stream is too large.");
                    return false;
                }
                // The copy may overlap, so the bytes are copied one by one.
                const size_t start = out->size() - distance;
                for (size_t i = 0; i < length; ++i) {
                    out->push_back((*out)[start + i]);
                }
            }
        } else {
            SetError(error, L"The compressed stream uses an unknown block type.");
            return false;
        }

        if (last) break;
    }
    return true;
}

} // namespace

const uint64_t kMaxEntrySize = 256ull * 1024ull * 1024ull;

bool Inflate(const uint8_t* data, size_t size, std::vector<uint8_t>* out,
             std::wstring* error) {
    if (!out) {
        SetError(error, L"No output buffer was supplied.");
        return false;
    }
    out->clear();
    if (!data && size > 0) {
        SetError(error, L"The compressed stream is damaged.");
        return false;
    }
    BitReader reader(data, size);
    if (!DecodeBlocks(&reader, out, error)) return false;
    if (reader.failed()) {
        SetError(error, L"The compressed stream ends too early.");
        return false;
    }
    return true;
}

bool ReadArchive(const uint8_t* data, size_t size, Archive* archive, std::wstring* error) {
    if (!archive) {
        SetError(error, L"No archive was supplied.");
        return false;
    }
    archive->entries.clear();
    if (!data || size < 22) {
        SetError(error, L"The archive is too small to be a ZIP file.");
        return false;
    }

    // The end of central directory record is at the end of the file, but a
    // comment may follow it.
    size_t end = 0;
    bool found = false;
    const size_t max_back = std::min<size_t>(size - 22, 65535);
    for (size_t back = 0; back <= max_back; ++back) {
        const size_t offset = size - 22 - back;
        if (ReadUInt32(data + offset) == kEndOfCentralDirectory) {
            end = offset;
            found = true;
            break;
        }
    }
    if (!found) {
        SetError(error, L"The archive has no central directory.");
        return false;
    }

    const uint16_t count = ReadUInt16(data + end + 10);
    const uint32_t directory_size = ReadUInt32(data + end + 12);
    const uint32_t directory_offset = ReadUInt32(data + end + 16);
    if (directory_offset == 0xffffffffu || directory_size == 0xffffffffu) {
        SetError(error, L"The archive uses ZIP64, which is not supported.");
        return false;
    }
    if (static_cast<uint64_t>(directory_offset) + directory_size > size) {
        SetError(error, L"The central directory of the archive is damaged.");
        return false;
    }

    size_t pos = directory_offset;
    for (uint16_t i = 0; i < count; ++i) {
        if (pos + 46 > size) {
            SetError(error, L"The central directory of the archive is damaged.");
            return false;
        }
        if (ReadUInt32(data + pos) != kCentralFileHeader) {
            SetError(error, L"The central directory of the archive is damaged.");
            return false;
        }
        const uint16_t method = ReadUInt16(data + pos + 10);
        const uint32_t compressed = ReadUInt32(data + pos + 20);
        const uint32_t uncompressed = ReadUInt32(data + pos + 24);
        const uint16_t name_length = ReadUInt16(data + pos + 28);
        const uint16_t extra_length = ReadUInt16(data + pos + 30);
        const uint16_t comment_length = ReadUInt16(data + pos + 32);
        const uint32_t local_offset = ReadUInt32(data + pos + 42);
        if (compressed == 0xffffffffu || uncompressed == 0xffffffffu ||
            local_offset == 0xffffffffu) {
            SetError(error, L"The archive uses ZIP64, which is not supported.");
            return false;
        }
        if (pos + 46 + name_length > size) {
            SetError(error, L"The central directory of the archive is damaged.");
            return false;
        }

        Entry entry;
        entry.name.assign(reinterpret_cast<const char*>(data + pos + 46), name_length);
        entry.method = method;
        entry.compressed_size = compressed;
        entry.uncompressed_size = uncompressed;
        entry.local_header_offset = local_offset;
        entry.is_directory = !entry.name.empty() && entry.name.back() == '/';
        archive->entries.push_back(entry);

        pos += 46u + name_length + extra_length + comment_length;
    }
    return true;
}

bool Extract(const uint8_t* data, size_t size, const Entry& entry,
             std::vector<uint8_t>* out, std::wstring* error) {
    if (!out) {
        SetError(error, L"No output buffer was supplied.");
        return false;
    }
    out->clear();
    if (!data) {
        SetError(error, L"The archive is damaged.");
        return false;
    }
    if (entry.uncompressed_size > kMaxEntrySize) {
        SetError(error, L"The entry of the archive is too large.");
        return false;
    }

    const size_t header = static_cast<size_t>(entry.local_header_offset);
    if (header + 30 > size) {
        SetError(error, L"The archive is damaged.");
        return false;
    }
    if (ReadUInt32(data + header) != kLocalFileHeader) {
        SetError(error, L"The archive is damaged.");
        return false;
    }
    const uint16_t name_length = ReadUInt16(data + header + 26);
    const uint16_t extra_length = ReadUInt16(data + header + 28);
    const uint64_t offset = static_cast<uint64_t>(header) + 30u + name_length + extra_length;
    if (offset + entry.compressed_size > size) {
        SetError(error, L"The archive is damaged.");
        return false;
    }

    const uint8_t* payload = data + static_cast<size_t>(offset);
    if (entry.method == 0) {
        out->assign(payload, payload + static_cast<size_t>(entry.compressed_size));
    } else if (entry.method == 8) {
        if (!Inflate(payload, static_cast<size_t>(entry.compressed_size), out, error)) {
            return false;
        }
    } else {
        SetError(error, L"The archive uses a compression method that is not supported.");
        return false;
    }

    if (entry.uncompressed_size != 0 && out->size() != entry.uncompressed_size) {
        SetError(error, L"The entry of the archive is damaged.");
        return false;
    }
    return true;
}

bool SafeRelativePath(const std::string& name, std::string* out) {
    if (!out) return false;
    out->clear();
    if (name.empty()) return false;

    std::string clean;
    size_t start = 0;
    while (start < name.size()) {
        size_t end = name.find('/', start);
        if (end == std::string::npos) end = name.size();
        const std::string part = name.substr(start, end - start);
        start = end + 1;
        if (part.empty() || part == ".") continue;
        if (part == "..") return false;  // the entry tries to escape the directory
        if (part.find('\\') != std::string::npos) return false;
        if (part.find(':') != std::string::npos) return false;
        if (!clean.empty()) clean += '/';
        clean += part;
    }
    if (clean.empty()) return false;
    *out = clean;
    return true;
}

} // namespace ierb::zip
