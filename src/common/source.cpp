#include "common/source.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>

namespace bminor {

std::string SourceLoc::str() const {
    std::string s;
    if (file) {
        s += file->name();
        s += ':';
    }
    s += shortStr();
    return s;
}

std::string SourceLoc::shortStr() const {
    return std::to_string(line) + ":" + std::to_string(column);
}

uint32_t countCodePoints(std::string_view s) {
    uint32_t n = 0;
    for (unsigned char c : s) {
        if (!isUtf8Continuation(c)) ++n;
    }
    return n;
}

SourceFile::SourceFile(std::string name, std::string text)
    : name_(std::move(name)), text_(std::move(text)) {
    lineStarts_.push_back(0);
    for (uint32_t i = 0; i < text_.size(); ++i) {
        if (text_[i] == '\n') lineStarts_.push_back(i + 1);
    }
}

std::unique_ptr<SourceFile> SourceFile::load(const std::string& path) {
    std::string text;
    if (path == "-") {
        text.assign(std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>());
        return std::make_unique<SourceFile>("<stdin>", std::move(text));
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open file '" + path + "'");
    std::ostringstream buf;
    buf << in.rdbuf();
    return std::make_unique<SourceFile>(path, buf.str());
}

std::string_view SourceFile::lineText(uint32_t line) const {
    if (line == 0 || line > lineStarts_.size()) return {};
    uint32_t begin = lineStarts_[line - 1];
    uint32_t end = (line < lineStarts_.size()) ? lineStarts_[line] - 1  // drop '\n'
                                               : static_cast<uint32_t>(text_.size());
    if (end > begin && text_[end - 1] == '\r') --end;  // tolerate CRLF files
    return std::string_view(text_).substr(begin, end - begin);
}

SourceLoc SourceFile::locForOffset(uint32_t offset) const {
    offset = std::min<uint32_t>(offset, static_cast<uint32_t>(text_.size()));
    // upper_bound gives the first line that starts *after* offset.
    auto it = std::upper_bound(lineStarts_.begin(), lineStarts_.end(), offset);
    uint32_t lineIdx = static_cast<uint32_t>(it - lineStarts_.begin()) - 1;
    uint32_t lineStart = lineStarts_[lineIdx];
    SourceLoc loc;
    loc.file = this;
    loc.line = lineIdx + 1;
    loc.column = countCodePoints(std::string_view(text_).substr(lineStart, offset - lineStart)) + 1;
    loc.offset = offset;
    return loc;
}

}  // namespace bminor
