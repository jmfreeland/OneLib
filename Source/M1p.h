// Lossless reader/writer for Moog One .m1p presets.
//
// A preset is ASCII text, one "key value" pair per line. Lines are kept as raw bytes, so
// parse -> serialize reproduces the input exactly and an edit changes only its own line.
#pragma once
#include <juce_core/juce_core.h>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace m1p
{
struct Error : std::runtime_error { using std::runtime_error::runtime_error; };

struct Change { std::string key; std::optional<std::string> a, b; };

class Preset
{
public:
    static Preset parse (const std::string& bytes);            // throws Error
    std::string serialize() const;

    bool has (const std::string& key) const { return index.count (key) > 0; }
    std::optional<std::string> raw (const std::string& key) const;   // value without the "#raw" marker
    juce::String text (const std::string& key) const;                // unquoted, {} if missing
    double number (const std::string& key) const;                    // 0 if missing
    bool flag (const std::string& key) const { return raw (key) == "true"; }

    // Both keep the type already in the file and throw Error if the value doesn't suit it.
    void setText (const std::string& key, const juce::String& value);
    void setNumber (const std::string& key, double value);

    // Everything that affects the sound, for spotting renamed duplicates.
    std::string soundText() const;

    static std::vector<Change> diff (const Preset& a, const Preset& b);

private:
    struct Line { std::string key, value; };
    Line& at (const std::string& key);

    std::vector<Line> lines;
    std::unordered_map<std::string, size_t> index;
};

juce::String unquote (const std::string& raw);
std::string formatNumber (double value);   // the One's style: single precision, "60.0", "1.3e-7"
} // namespace m1p
