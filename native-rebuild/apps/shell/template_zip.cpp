#include "apps/shell/template_zip.h"
#include <algorithm>
#include <array>
#include <stdexcept>

#define MINIZ_NO_ARCHIVE_APIS
#define MINIZ_NO_DEFLATE_APIS
#define MINIZ_NO_ZLIB_APIS
#define MINIZ_NO_MALLOC
#include "vendor/miniz/miniz_tinfl.h"

namespace kongdesktop::shell::template_zip {
namespace {
constexpr uint32_t Local = 0x04034b50, Central = 0x02014b50, End = 0x06054b50;
void Require(bool ok) {
    if (!ok) throw std::runtime_error("ZIP 模板无效、已损坏或使用了不支持的压缩方式");
}
uint32_t Crc(uint32_t current, const char *data, size_t count) {
    static const auto table = [] {
        std::array<uint32_t, 256> values{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t v = i;
            for (int j = 0; j < 8; ++j)
                v = (v >> 1) ^ ((v & 1) ? 0xedb88320u : 0u);
            values[i] = v;
        }
        return values;
    }();
    for (size_t i = 0; i < count; ++i)
        current = (current >> 8) ^ table[(current ^ static_cast<unsigned char>(data[i])) & 255];
    return current;
}
uint32_t U16(const std::string &data, size_t pos) {
    return static_cast<uint8_t>(data.at(pos)) | (uint32_t(static_cast<uint8_t>(data.at(pos + 1))) << 8);
}
uint32_t U32(const std::string &data, size_t pos) { return U16(data, pos) | (U16(data, pos + 2) << 16); }
void Put(std::ostream &out, uint32_t value, unsigned bytes = 4) {
    for (unsigned i = 0; i < bytes; ++i)
        out.put(static_cast<char>((value >> (8 * i)) & 255));
}
uint32_t Position(std::ostream &out) {
    const auto position = static_cast<std::streamoff>(out.tellp());
    if (position < 0 || !out) throw std::runtime_error("写入 ZIP 失败");
    if (static_cast<uint64_t>(position) > MaxBytes) throw std::runtime_error("模板超过 ZIP 的 4 GiB 限制");
    return static_cast<uint32_t>(position);
}
} // namespace

Reader::Reader(const std::filesystem::path &path) : input_(path, std::ios::binary) {
    const auto size = std::filesystem::file_size(path);
    Require(size >= 22 && size <= MaxBytes);
    auto read = [&](uint64_t offset, size_t n) {
        Require(offset <= size && n <= size - offset);
        std::string result(n, '\0');
        Require(bool(input_.seekg(offset).read(result.data(), n)));
        return result;
    };
    const auto tail = read(size - std::min<uint64_t>(size, 65557), std::min<uint64_t>(size, 65557));
    auto end = tail.size() - 22;
    while (U32(tail, end) != End || end + 22 + U16(tail, end + 20) != tail.size()) {
        Require(end != 0);
        --end;
    }
    const auto count = U16(tail, end + 10);
    Require(count > 0 && count <= 2050 && U32(tail, end + 4) == 0 && U16(tail, end + 8) == count);
    const uint64_t central = U32(tail, end + 16), stop = size - tail.size() + end;
    Require(central + U32(tail, end + 12) == stop);
    uint64_t cursor = central, total = 0;
    bool hasFolder = false;
    for (unsigned i = 0; i < count; ++i) {
        const auto h = read(cursor, 46);
        const auto flags = U16(h, 8), method = U16(h, 10), length = U16(h, 28);
        const auto mode = U16(h, 40) & 0170000;
        Require(U32(h, 0) == Central && U16(h, 34) == 0 && !(flags & ~0x80eu) && (method == 0 || method == 8) &&
                length > 0 && length <= 160 && (mode == 0 || mode == 0100000 || mode == 0040000));
        auto name = read(cursor + 46, length);
        cursor += 46ULL + length + U16(h, 30) + U16(h, 32);
        const uint64_t local = U32(h, 42);
        const auto header = read(local, 30);
        Require(U32(header, 0) == Local && U16(header, 6) == flags && U16(header, 8) == method &&
                U16(header, 26) == length && read(local + 30, length) == name);
        Entry entry{local + 30 + length + U16(header, 28), U32(h, 20), U32(h, 24), U32(h, 16), method == 8};
        Require(entry.offset + entry.packed <= central && (entry.deflated || entry.size == entry.packed));
        if (!(flags & 8))
            Require(U32(header, 14) == entry.crc && U32(header, 18) == entry.packed &&
                    U32(header, 22) == entry.size);
        total += entry.size;
        Require(total <= MaxBytes);
        std::replace(name.begin(), name.end(), '\\', '/');
        if (name == "assets/") {
            Require(!hasFolder && entry.size == 0);
            hasFolder = true;
            continue;
        }
        Require(mode != 0040000 && (name == "template.json" || name.rfind("assets/", 0) == 0) &&
                entries_.emplace(name, entry).second);
    }
    Require(cursor == stop && entries_.count("template.json"));
}

void Reader::Extract(const std::string &name, uint64_t limit, const Sink &sink) {
    auto found = entries_.find(name);
    if (found == entries_.end()) throw std::runtime_error("ZIP 中缺少模板资源");
    const auto &e = found->second;
    Require(e.size <= limit && bool(input_.seekg(e.offset)));
    uint32_t crc = ~0u;
    uint64_t remaining = e.packed, written = 0;
    auto emit = [&](const char *data, size_t n) {
        Require(n <= e.size - written);
        crc = Crc(crc, data, n);
        written += n;
        sink(data, n);
    };
    std::array<mz_uint8, 65536> buffer;
    auto refill = [&]() {
        auto n = static_cast<size_t>(std::min<uint64_t>(remaining, buffer.size()));
        Require(bool(input_.read(reinterpret_cast<char *>(buffer.data()), n)));
        remaining -= n;
        return n;
    };
    if (!e.deflated) {
        while (remaining) {
            const auto n = refill();
            emit(reinterpret_cast<const char *>(buffer.data()), n);
        }
    } else {
        tinfl_decompressor decoder{};
        tinfl_init(&decoder);
        std::array<mz_uint8, TINFL_LZ_DICT_SIZE> output{};
        size_t pos = 0, available = 0, at = 0;
        for (;;) {
            if (pos == available && remaining) {
                available = refill();
                pos = 0;
            }
            size_t used = available - pos, n = output.size() - at;
            const auto status = tinfl_decompress(&decoder, buffer.data() + pos, &used, output.data(),
                                                 output.data() + at, &n, remaining ? TINFL_FLAG_HAS_MORE_INPUT : 0);
            pos += used;
            emit(reinterpret_cast<const char *>(output.data() + at), n);
            at = (at + n) % output.size();
            if (status == TINFL_STATUS_DONE) {
                Require(pos == available && remaining == 0);
                break;
            }
            Require((used || n) && (status == TINFL_STATUS_HAS_MORE_OUTPUT ||
                                    (status == TINFL_STATUS_NEEDS_MORE_INPUT && remaining && pos == available)));
        }
    }
    Require(written == e.size && ~crc == e.crc);
}

// Media is already compressed. Store entries verbatim and backfill the CRC
// so ordinary ZIP tools can read the archive without a data descriptor.
Writer::Writer(const std::filesystem::path &path) : output_(path, std::ios::binary) {}
void Writer::Header(const Entry &e, bool central) {
    auto &out = output_;
    Put(out, central ? Central : Local);
    if (central) Put(out, 20, 2);
    Put(out, 20, 2);
    Put(out, 0x800, 2);
    Put(out, 0, 2);
    Put(out, 0x00210000); // DOS epoch
    Put(out, e.crc);
    Put(out, e.size);
    Put(out, e.size);
    Put(out, static_cast<uint32_t>(e.name.size()), 2);
    Put(out, 0, 2);
    if (central) {
        Put(out, 0);
        Put(out, 0, 2);
        Put(out, 0);
        Put(out, e.offset);
    }
    out << e.name;
}
void Writer::Add(const std::string &name, const Source &source) {
    Require(!name.empty() && name.size() <= 160 && entries_.size() < 2049);
    Entry e{name, Position(output_), 0, ~0u};
    Header(e, false);
    source([&](const char *data, size_t n) {
        if (n > MaxBytes - e.size) throw std::runtime_error("模板资源过大");
        e.size += static_cast<uint32_t>(n);
        e.crc = Crc(e.crc, data, n);
        if (!output_.write(data, n)) throw std::runtime_error("写入 ZIP 失败");
    });
    e.crc = ~e.crc;
    const auto end = Position(output_);
    output_.seekp(e.offset);
    Header(e, false);
    output_.seekp(end);
    entries_.push_back(e);
}
void Writer::Finish() {
    const auto start = Position(output_);
    for (const auto &e : entries_)
        Header(e, true);
    const auto size = Position(output_) - start;
    const auto count = static_cast<uint32_t>(entries_.size());
    Put(output_, End);
    Put(output_, 0);
    Put(output_, count, 2);
    Put(output_, count, 2);
    Put(output_, size);
    Put(output_, start);
    Put(output_, 0, 2);
    Position(output_);
    output_.close();
    if (!output_) throw std::runtime_error("保存 ZIP 失败");
}
} // namespace kongdesktop::shell::template_zip
