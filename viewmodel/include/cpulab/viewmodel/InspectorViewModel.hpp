// SPDX-License-Identifier: GPL-2.0-only
// The data behind the File Inspector workspace (requirements F-FILE1 to F-FILE8).
#pragma once

#include "cpulab/core/Expected.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace cpulab::viewmodel {

struct SummaryRow {
    std::string label;
    std::string value;
};

struct RegionRow {
    std::string label;
    std::string start; ///< hex file offset
    std::string end;   ///< hex offset of the last byte + 1
    std::string size;  ///< in plain words
    std::uint64_t startOffset = 0;
    double share = 0.0; ///< part of the whole file, 0 to 1, for the layout bar
};

struct FieldRow {
    std::string name;
    std::string offset;
    std::string value;
    std::string meaning;
    std::uint64_t offsetValue = 0;
};

struct SectionRow {
    std::string name;
    std::string fileStart;
    std::string fileEnd;
    std::string memoryAddress;
    std::string flags;
    std::uint64_t fileOffset = 0;
};

struct StringRow {
    std::string offset;
    std::string encoding; ///< "ASCII" or "UTF-16"
    std::string text;
    std::uint64_t offsetValue = 0;
};

struct HeaderRow {
    std::string offset;
    std::string name;
    std::string confidence; ///< "Strong" or "Weak"
    std::string note;
    std::uint64_t offsetValue = 0;
};

struct HexRow {
    std::uint64_t offset = 0;
    std::string offsetText;
    std::string hexText;
    std::string ascii;
};

class InspectorViewModel {
  public:
    /// Takes a copy of the file's bytes. Damaged files never throw: problems are listed instead.
    void open(std::string fileName, std::vector<std::uint8_t> bytes);
    [[nodiscard]] bool hasFile() const noexcept { return opened_; }
    [[nodiscard]] const std::string& fileName() const noexcept { return fileName_; }
    [[nodiscard]] std::uint64_t byteCount() const noexcept { return bytes_.size(); }

    [[nodiscard]] const std::vector<SummaryRow>& summary() const noexcept { return summary_; }
    [[nodiscard]] const std::vector<RegionRow>& layout() const noexcept { return layout_; }
    [[nodiscard]] const std::vector<FieldRow>& headerFields() const noexcept { return fields_; }
    [[nodiscard]] const std::vector<SectionRow>& sections() const noexcept { return sections_; }
    [[nodiscard]] const std::vector<HeaderRow>& embeddedHeaders() const noexcept {
        return headers_;
    }
    [[nodiscard]] const std::vector<std::string>& problems() const noexcept { return problems_; }
    /// Readable text inside the file, at most `maxRows` rows.
    [[nodiscard]] std::vector<StringRow> strings(std::size_t minLength = 4,
                                                 std::size_t maxRows = 5000) const;
    /// Finds bytes ("4D 5A ?? 00") or text ("Hello") and returns their offsets.
    [[nodiscard]] Expected<std::vector<std::uint64_t>> search(std::string_view query,
                                                              bool asText) const;
    /// 16-byte rows of the file starting at `offset`.
    [[nodiscard]] std::vector<HexRow> hexRows(std::uint64_t offset, std::size_t rows = 32) const;
    /// Entropy of each 256-byte block, from 0 to 8, for the "looks packed or encrypted" strip.
    [[nodiscard]] std::vector<double> entropy() const;

  private:
    bool opened_ = false;
    std::string fileName_;
    std::vector<std::uint8_t> bytes_;
    std::vector<SummaryRow> summary_;
    std::vector<RegionRow> layout_;
    std::vector<FieldRow> fields_;
    std::vector<SectionRow> sections_;
    std::vector<HeaderRow> headers_;
    std::vector<std::string> problems_;
    std::vector<double> entropy_; ///< worked out once in open(), which may run off the UI thread
};

} // namespace cpulab::viewmodel
