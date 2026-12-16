// SPDX-License-Identifier: GPL-2.0-only
#include "cpulab/viewmodel/InspectorViewModel.hpp"

#include "cpulab/inspect/Executable.hpp"
#include "cpulab/inspect/FileView.hpp"
#include "cpulab/inspect/Formats.hpp"
#include "cpulab/inspect/Strings.hpp"
#include "cpulab/viewmodel/Format.hpp"

#include <algorithm>

namespace cpulab::viewmodel {

namespace {

unsigned offsetDigits(std::uint64_t fileSize) {
    return fileSize > 0xFFFF'FFFFULL ? 16U : 8U;
}

} // namespace

void InspectorViewModel::open(std::string fileName, std::vector<std::uint8_t> bytes) {
    opened_ = true;
    fileName_ = std::move(fileName);
    bytes_ = std::move(bytes);
    summary_.clear();
    layout_.clear();
    fields_.clear();
    sections_.clear();
    headers_.clear();
    problems_.clear();

    const inspect::FileView file(bytes_);
    entropy_ = inspect::blockEntropy(file);
    const unsigned digits = offsetDigits(bytes_.size());
    const auto total = static_cast<double>(std::max<std::size_t>(bytes_.size(), 1));

    summary_.push_back({"File", fileName_});
    summary_.push_back(
        {"Size", fileSize(bytes_.size()) + " (" + hex(bytes_.size(), digits) + "h)"});
    const auto formats = inspect::detectFormat(file);
    summary_.push_back({"Type", formats.empty() ? "Not recognised" : formats.front().name});
    if (!formats.empty()) {
        summary_.push_back({"Signature", formats.front().signature});
    }

    auto addRegion = [&](const inspect::Region& r) {
        RegionRow row;
        row.label = r.label;
        row.start = hex(r.start, digits);
        row.end = hex(r.end, digits);
        row.size = fileSize(r.size());
        row.startOffset = r.start;
        row.share = static_cast<double>(r.size()) / total;
        layout_.push_back(std::move(row));
    };

    if (const auto exe = inspect::parseExecutable(file)) {
        summary_.push_back({"Format", exe->format});
        if (!exe->machine.empty()) {
            summary_.push_back({"CPU", exe->machine});
        }
        if (!exe->subsystem.empty()) {
            summary_.push_back({"Subsystem", exe->subsystem});
        }
        summary_.push_back({"Entry point", hex(exe->entryPoint, digits) + "h"});
        if (exe->entryFileOffset) {
            summary_.push_back({"Entry in file", hex(*exe->entryFileOffset, digits) + "h"});
        }
        if (exe->imageBase != 0) {
            summary_.push_back({"Image base", hex(exe->imageBase, 16) + "h"});
        }
        summary_.push_back({"Program ends at", hex(exe->imageEnd, digits) + "h"});
        if (exe->overlaySize > 0) {
            summary_.push_back({"Extra data after the end", fileSize(exe->overlaySize)});
        }
        for (const auto& r : exe->layout) {
            addRegion(r);
        }
        auto addFields = [&](const std::vector<inspect::Field>& list) {
            for (const auto& f : list) {
                FieldRow row;
                row.name = f.name;
                row.offset = hex(f.offset, digits);
                row.value = hex(f.value,
                                static_cast<unsigned>(std::clamp<std::uint64_t>(f.size, 1, 8) * 2));
                row.meaning = f.meaning;
                row.offsetValue = f.offset;
                fields_.push_back(std::move(row));
            }
        };
        if (exe->mz) {
            addFields(exe->mz->fields);
        }
        addFields(exe->headerFields);
        for (const auto& s : exe->sections) {
            SectionRow row;
            row.name = s.name;
            row.fileStart = hex(s.fileOffset, digits);
            row.fileEnd = hex(s.fileOffset + s.fileSize, digits);
            row.memoryAddress = hex(s.virtualAddress, 8);
            row.flags = s.flagText;
            row.fileOffset = s.fileOffset;
            sections_.push_back(std::move(row));
        }
        problems_ = exe->problems;
    } else if (!bytes_.empty()) {
        addRegion({0, bytes_.size(), formats.empty() ? "Data" : formats.front().name});
    }

    for (const auto& h : inspect::findEmbeddedHeaders(file, 500)) {
        HeaderRow row;
        row.offset = hex(h.offset, digits);
        row.name = h.name;
        row.confidence = h.confidence == inspect::Confidence::Strong ? "Strong" : "Weak";
        row.note = h.note;
        row.offsetValue = h.offset;
        headers_.push_back(std::move(row));
    }
}

std::vector<StringRow> InspectorViewModel::strings(std::size_t minLength,
                                                   std::size_t maxRows) const {
    std::vector<StringRow> rows;
    const inspect::FileView file(bytes_);
    const unsigned digits = offsetDigits(bytes_.size());
    for (const auto& s : inspect::findStrings(file, minLength, maxRows)) {
        rows.push_back({hex(s.offset, digits),
                        s.encoding == inspect::TextEncoding::Ascii ? "ASCII" : "UTF-16", s.text,
                        s.offset});
    }
    return rows;
}

Expected<std::vector<std::uint64_t>> InspectorViewModel::search(std::string_view query,
                                                                bool asText) const {
    if (query.empty()) {
        return Error{"Type something to search for."};
    }
    const inspect::FileView file(bytes_);
    if (asText) {
        return inspect::findPattern(file, inspect::textPattern(query));
    }
    auto pattern = inspect::parsePattern(query);
    if (!pattern) {
        return Error{pattern.error()};
    }
    return inspect::findPattern(file, *pattern);
}

std::vector<HexRow> InspectorViewModel::hexRows(std::uint64_t offset, std::size_t rows) const {
    std::vector<HexRow> out;
    const inspect::FileView file(bytes_);
    const unsigned digits = offsetDigits(bytes_.size());
    offset -= offset % 16;
    for (std::size_t r = 0; r < rows; ++r) {
        const std::uint64_t at = offset + r * 16;
        if (at >= bytes_.size()) {
            break;
        }
        const auto slice = file.slice(at, std::min<std::uint64_t>(16, bytes_.size() - at));
        out.push_back({at, hex(at, digits), hexBytes(slice), asciiColumn(slice)});
    }
    return out;
}

std::vector<double> InspectorViewModel::entropy() const {
    return entropy_;
}

} // namespace cpulab::viewmodel
