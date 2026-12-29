#include "Wire.hpp"

#include <bit>
#include <cmath>
#include <set>

namespace openxml::protocol {
namespace {
// Definite-length CBOR and MessagePack share the same bounded tree. Lengths
// are checked against the remaining input before allocating or narrowing.
class Reader {
    std::string_view data;
    bool cbor;
    size_t remaining{max_values};

    bool read(unsigned width, uint64_t& number) {
        if (data.size() < width) return false;
        number = 0;
        for (unsigned i = 0; i < width; ++i)
            number = (number << 8) | static_cast<uint8_t>(data[i]);
        data.remove_prefix(width);
        return true;
    }

    bool string(uint64_t size, bool binary, Value& out) {
        if (size > data.size()) return false;
        auto s = data.substr(0, static_cast<size_t>(size));
        data.remove_prefix(s.size());
        size_t offset{};
        if (!binary && !ValidateUtf8(s, offset)) return false;
        if (binary) out = Bytes{std::string(s)};
        else out = s;
        return true;
    }

    bool container(uint64_t size, bool map, unsigned depth, Value& out) {
        const auto width = map ? 2 : 1;
        if (size > data.size() / width || size > remaining) return false;
        if (map) {
            JsonObject fields;
            std::set<std::string> keys;
            for (uint64_t i = 0; i < size; ++i) {
                Value key, child;
                if (!value(key, depth + 1, true) ||
                    !keys.insert(std::get<std::string>(key.value)).second || !value(child, depth + 1)) return false;
                fields.emplace_back(std::move(std::get<std::string>(key.value)), std::move(child));
            }
            out = std::move(fields);
        } else {
            JsonArray array;
            for (uint64_t i = 0; i < size; ++i) {
                Value child;
                if (!value(child, depth + 1)) return false;
                array.push_back(std::move(child));
            }
            out = std::move(array);
        }
        return true;
    }

    static bool floating(uint64_t bits, unsigned width, Value& out) {
        double d;
        if (width == 8) d = std::bit_cast<double>(bits);
        else if (width == 4) d = std::bit_cast<float>(static_cast<uint32_t>(bits));
        else {
            const int exponent = (bits >> 10) & 31;
            if (exponent == 31) return false;
            d = std::ldexp(double((bits & 1023) + (exponent ? 1024 : 0)), exponent ? exponent - 25 : -24);
            if (bits & 0x8000) d = -d;
        }
        if (!std::isfinite(d)) return false;
        out = d;
        return true;
    }

    bool read_cbor(uint8_t tag, Value& out, unsigned depth) {
        const unsigned info = tag & 31;
        if (info > 27) return false; // reserved or indefinite
        uint64_t n = info;
        const unsigned width = info < 24 ? 0 : 1u << (info - 24);
        if (width && !read(width, n)) return false;
        switch (tag >> 5) {
        case 0: out = n; return true;
        case 1:
            if (n > INT64_MAX) return false;
            out = -1 - static_cast<int64_t>(n);
            return true;
        case 2: case 3: return string(n, tag < 0x60, out);
        case 4: case 5: return container(n, tag >= 0xa0, depth, out);
        case 7:
            if (info == 20 || info == 21) { out = info == 21; return true; }
            if (info == 22) { out = nullptr; return true; }
            return width >= 2 && floating(n, width, out);
        default: return false;
        }
    }

    bool read_msgpack(uint8_t tag, Value& out, unsigned depth) {
        if (tag <= 0x7f) { out = int(tag); return true; }
        if (tag >= 0xe0) { out = int(tag) - 256; return true; }
        if (tag < 0xa0) return container(tag & 15, tag < 0x90, depth, out);
        if (tag < 0xc0) return string(tag & 31, false, out);
        uint64_t n{};
        switch (tag) {
        case 0xc0: out = nullptr; return true;
        case 0xc2: case 0xc3: out = tag == 0xc3; return true;
        case 0xc4: case 0xc5: case 0xc6:
            return read(1u << (tag - 0xc4), n) && string(n, true, out);
        case 0xca: case 0xcb: {
            const unsigned width = tag == 0xca ? 4 : 8;
            return read(width, n) && floating(n, width, out);
        }
        case 0xd9: case 0xda: case 0xdb:
            return read(1u << (tag - 0xd9), n) && string(n, false, out);
        case 0xdc: case 0xdd: case 0xde: case 0xdf:
            return read(tag & 1 ? 4 : 2, n) && container(n, tag >= 0xde, depth, out);
        default:
            if (tag < 0xcc || tag > 0xd3) return false; // reserved or extension
            const unsigned width = 1u << (tag & 3);
            if (!read(width, n)) return false;
            if (tag < 0xd0) out = n;
            else {
                if (width < 8 && (n >> (width * 8 - 1))) n |= UINT64_MAX << (width * 8);
                out = std::bit_cast<int64_t>(n);
            }
            return true;
        }
    }

    bool value(Value& out, unsigned depth, bool key = false) {
        if (data.empty() || depth > max_depth || !remaining) return false;
        const auto tag = static_cast<uint8_t>(data.front());
        if (key) {
            // Like JSON, count values only and reject non-text keys before recursion.
            if (cbor ? (tag >> 5) != 3 : (tag >> 5) != 5 && (tag < 0xd9 || tag > 0xdb)) return false;
        } else --remaining;
        data.remove_prefix(1);
        return cbor ? read_cbor(tag, out, depth) : read_msgpack(tag, out, depth);
    }

public:
    Reader(std::string_view src, bool is_cbor) : data(src), cbor(is_cbor) {}
    bool parse(Value& out) { return value(out, 0) && data.empty(); }
};

class Writer {
    bool cbor;
    std::string data;

    void byte(uint8_t n) { data.push_back(static_cast<char>(n)); }
    void number(uint64_t n, unsigned width) {
        while (width) byte(static_cast<uint8_t>(n >> (8 * --width)));
    }
    // CBOR additional info and MessagePack integer/string sizes use the
    // same 1, 2, 4, 8 byte progression.
    void sized(uint8_t base, uint64_t n) {
        unsigned index = n <= UINT8_MAX ? 0 : n <= UINT16_MAX ? 1 : n <= UINT32_MAX ? 2 : 3;
        byte(static_cast<uint8_t>(base + index));
        number(n, 1u << index);
    }
    void head(uint8_t major, uint64_t n) {
        if (n < 24) byte(static_cast<uint8_t>((major << 5) | n));
        else sized(static_cast<uint8_t>((major << 5) | 24), n);
    }
    void string(std::string_view s, bool binary = false) {
        if (cbor) head(binary ? 2 : 3, s.size());
        else if (!binary && s.size() < 32) byte(static_cast<uint8_t>(0xa0 | s.size()));
        else sized(binary ? 0xc4 : 0xd9, s.size());
        data.append(s);
    }
    void container(size_t n, bool map) {
        if (cbor) head(map ? 5 : 4, n);
        else if (n < 16) byte(static_cast<uint8_t>((map ? 0x80 : 0x90) | n));
        else {
            byte(static_cast<uint8_t>((map ? 0xde : 0xdc) + (n > UINT16_MAX)));
            number(n, n <= UINT16_MAX ? 2 : 4);
        }
    }
    void value(const Value& v) {
        if (v.IsNull()) byte(cbor ? 0xf6 : 0xc0);
        else if (v.IsBool()) byte(static_cast<uint8_t>((cbor ? 0xf4 : 0xc2) + v.AsBool()));
        else if (v.IsString()) string(v.AsStringView());
        else if (auto b = std::get_if<Bytes>(&v.value)) string(b->data, true);
        else if (auto a = v.AsArrayPtr()) {
            container(a->size(), false);
            for (auto& item : *a) value(item);
        } else if (auto o = v.AsObjectPtr()) {
            container(o->size(), true);
            for (auto& [key, child] : *o) { string(key); value(child); }
        } else if (auto d = std::get_if<double>(&v.value)) {
            byte(cbor ? 0xfb : 0xcb);
            number(std::bit_cast<uint64_t>(*d), 8);
        } else if (v.IsInt() && v.AsInt() < 0) {
            const auto n = v.AsInt();
            if (cbor) head(1, static_cast<uint64_t>(-1 - n));
            else if (n >= -32) byte(static_cast<uint8_t>(n));
            else {
                const unsigned index = n >= INT8_MIN ? 0 : n >= INT16_MIN ? 1 : n >= INT32_MIN ? 2 : 3;
                byte(static_cast<uint8_t>(0xd0 + index));
                number(static_cast<uint64_t>(n), 1u << index);
            }
        } else {
            const auto n = v.IsInt() ? static_cast<uint64_t>(v.AsInt()) : std::get<uint64_t>(v.value);
            if (cbor) head(0, n);
            else if (n <= 127) byte(static_cast<uint8_t>(n));
            else sized(0xcc, n);
        }
    }
public:
    explicit Writer(bool is_cbor) : cbor(is_cbor) {}
    std::string write(const Value& v) { value(v); return std::move(data); }
};
} // namespace

std::expected<Value, int> parse(Encoding format, std::string_view payload) {
    if (payload.size() > max_payload) return std::unexpected(OPENXML_ERR_INVALID_ARGUMENT);
    if (format == Encoding::Json) {
        auto parsed = ParseJson(payload);
        if (parsed) return std::move(*parsed);
    } else if (format == Encoding::Cbor || format == Encoding::MsgPack) {
        Value v;
        if (Reader(payload, format == Encoding::Cbor).parse(v)) return v;
    }
    return std::unexpected(OPENXML_ERR_INVALID_ARGUMENT);
}

std::string encode(Encoding format, const Value& value) {
    if (format == Encoding::Json) return DumpJson(value);
    return Writer(format == Encoding::Cbor).write(value);
}

std::expected<std::string, int> transcode(Encoding from, Encoding to, std::string_view payload) {
    if (to != Encoding::Json && to != Encoding::Cbor && to != Encoding::MsgPack)
        return std::unexpected(OPENXML_ERR_INVALID_ARGUMENT);
    auto value = parse(from, payload);
    if (!value) return std::unexpected(value.error());
    return encode(to, *value);
}
} // namespace openxml::protocol
