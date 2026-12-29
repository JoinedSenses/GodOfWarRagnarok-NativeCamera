#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <utility>

namespace NativeCameraScan {

constexpr std::uint32_t kExecute = 0x20000000;
constexpr std::uint32_t kRead = 0x40000000;
constexpr std::uint32_t kWrite = 0x80000000;
constexpr std::uint32_t kDiscardable = 0x02000000;

struct Section {
    std::string name;
    std::size_t rva, virtualSize, scanSize;
    std::uint32_t flags;

    bool Contains(std::size_t offset, std::size_t len) const {
        return offset >= rva && offset - rva <= virtualSize &&
               len <= virtualSize - (offset - rva);
    }
    bool ScanContains(std::size_t offset, std::size_t len) const {
        return offset >= rva && offset-rva <= scanSize && len <= scanSize-(offset-rva);
    }
    bool IsText() const { return name == ".text" && (flags & kExecute) && (flags & kRead); }
    bool IsData() const {
        return (name == ".rdata" || name == ".data" || name == "_RDATA") &&
               (flags & kRead) && !(flags & (kExecute | kDiscardable));
    }
};

struct Image {
    const std::uint8_t* data = nullptr;
    std::size_t size = 0;
    std::uintptr_t virtualBase = 0; // actual runtime module base; simulated for offline tests
    std::vector<Section> sections;

    bool Contains(std::size_t offset, std::size_t n) const {
        return offset <= size && n <= size - offset;
    }
    template <class T>
    bool Read(std::size_t offset, T& value) const {
        if (!Contains(offset, sizeof(T))) return false;
        std::memcpy(&value, data + offset, sizeof(T));
        return true;
    }
    const Section* Text() const {
        const Section* found = nullptr;
        for (const auto& s : sections) {
            if (!s.IsText()) continue;
            if (found) return nullptr;
            found = &s;
        }
        return found;
    }
    const Section* DataAt(std::size_t rva, std::size_t n, bool rawOnly = true) const {
        for (const auto& s : sections) {
            if (s.IsData() && s.Contains(rva, n) &&
                (!rawOnly || s.ScanContains(rva,n)))
                return &s;
        }
        return nullptr;
    }
    bool AddressToRva(std::uint64_t address, std::size_t& rva) const {
        if (address < virtualBase || address - virtualBase >= size) return false;
        rva = static_cast<std::size_t>(address - virtualBase);
        return true;
    }
};

// Parse a PE32+ mapped image (not a raw file). No Windows headers required,
// so the exact same resolver can be tested against a reconstructed local PE.
inline bool ParseMappedImage(const void* memory, std::size_t length,
                             std::uintptr_t virtualBase, Image& image, std::string& error) {
    image = {};
    if (!memory || length < 4096 || !virtualBase) {
        error = "invalid mapped module"; return false;
    }
    Image view;
    view.data = static_cast<const std::uint8_t*>(memory);
    view.size = length;
    view.virtualBase = virtualBase;
    std::uint16_t mz, machine, count, optionalSize, magic;
    std::uint32_t pe, sig, imageSize, headersSize;
    if (!view.Read(0, mz) || mz != 0x5a4d || !view.Read(0x3c, pe) ||
        pe > 4096-24 || !view.Contains(pe, 24) || !view.Read(pe, sig) || sig != 0x4550 ||
        !view.Read(pe+4, machine) || machine != 0x8664 ||
        !view.Read(pe+6, count) || count == 0 || count > 96 ||
        !view.Read(pe+20, optionalSize) || optionalSize < 112 ||
        optionalSize > 4096-(std::size_t(pe)+24) ||
        !view.Contains(std::size_t(pe)+24, optionalSize) ||
        !view.Read(pe+24, magic) || magic != 0x20b ||
        !view.Read(pe+24+56, imageSize) || imageSize < 4096 || imageSize > length ||
        !view.Read(pe+24+60, headersSize) || headersSize > imageSize || headersSize > 4096) {
        error = "not a valid x64 PE image"; return false;
    }
    const std::size_t table = std::size_t(pe)+24+optionalSize;
    // The supplied game declares SizeOfHeaders=0x400 but its last section
    // header ends at 0x408. Both are inside the mapped first page.
    if (table > 4096 || std::size_t(count)*40 > 4096-table) {
        error = "invalid PE section table"; return false;
    }
    view.size = imageSize;
    for (std::size_t i=0; i<count; ++i) {
        const auto off = table + i*40;
        char name[9]{};
        std::memcpy(name, view.data+off, 8);
        std::uint32_t vs, rva, raw, flags;
        if (!view.Read(off+8, vs) || !view.Read(off+12, rva) ||
            !view.Read(off+16, raw) || !view.Read(off+36, flags)) {
            error = "truncated section header"; return false;
        }
        const std::size_t virtualSize = vs ? vs : raw;
        if (!virtualSize) continue;
        if (rva < headersSize || !view.Contains(rva, virtualSize)) {
            error = "section outside mapped image"; return false;
        }
        view.sections.push_back({name, rva, virtualSize,
                                 std::min<std::size_t>(virtualSize, raw), flags});
    }
    for (std::size_t i=0; i<view.sections.size(); ++i) {
        const auto& a = view.sections[i];
        for (std::size_t j=i+1; j<view.sections.size(); ++j) {
            const auto& b = view.sections[j];
            if (a.rva < b.rva+b.virtualSize && b.rva < a.rva+a.virtualSize) {
                error = "overlapping mapped sections"; return false;
            }
        }
    }
    if (!view.Text() || !view.Text()->scanSize) {
        error = "no unique readable executable .text section"; return false;
    }
    image = std::move(view);
    return true;
}

} // namespace NativeCameraScan
