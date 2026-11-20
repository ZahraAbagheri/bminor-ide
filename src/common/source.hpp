// source.hpp - source buffers and source locations.
//
// Every token and every AST node carries a SourceLoc so that later phases
// (diagnostics, IDE navigation, hover) can point back into the original text.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace bminor {

class SourceFile;

/// A position inside a SourceFile.
///  - line and column are 1-based (0 means "unknown location");
///  - column counts Unicode code points, not bytes, so a Persian comment
///    earlier on a line does not shift the reported column of later tokens;
///  - offset is the 0-based byte offset into the file text.
struct SourceLoc {
    const SourceFile* file = nullptr;
    uint32_t line = 0;
    uint32_t column = 0;
    uint32_t offset = 0;

    bool valid() const { return line != 0; }
    /// "name:line:col" (or "line:col" when no file is attached).
    std::string str() const;
    /// "line:col"
    std::string shortStr() const;
};

/// An immutable, in-memory copy of one source file.
/// Not copyable or movable: SourceLocs keep a pointer to it.
class SourceFile {
public:
    SourceFile(std::string name, std::string text);
    SourceFile(const SourceFile&) = delete;
    SourceFile& operator=(const SourceFile&) = delete;

    /// Reads a file from disk ("-" means standard input).
    /// Throws std::runtime_error if the file cannot be read.
    static std::unique_ptr<SourceFile> load(const std::string& path);

    const std::string& name() const { return name_; }
    const std::string& text() const { return text_; }

    uint32_t lineCount() const { return static_cast<uint32_t>(lineStarts_.size()); }
    /// Text of a 1-based line, without the trailing "\n" or "\r\n".
    std::string_view lineText(uint32_t line) const;
    /// Converts a byte offset into a full SourceLoc (binary search on line starts).
    SourceLoc locForOffset(uint32_t offset) const;

private:
    std::string name_;
    std::string text_;
    std::vector<uint32_t> lineStarts_;  // byte offset where each line begins
};

/// True for UTF-8 continuation bytes (10xxxxxx). Such bytes do not start a
/// new code point and therefore do not advance the column counter.
inline bool isUtf8Continuation(unsigned char c) { return (c & 0xC0) == 0x80; }

/// Number of code points in a UTF-8 byte range.
uint32_t countCodePoints(std::string_view s);

}  // namespace bminor
