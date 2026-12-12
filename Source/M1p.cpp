#include "M1p.h"
#include <algorithm>
#include <cmath>

namespace m1p
{
namespace
{
const std::string marker = " #raw";

std::string withoutMarker (const std::string& v)
{
    if (v.size() >= marker.size() && v.compare (v.size() - marker.size(), marker.size(), marker) == 0)
        return v.substr (0, v.size() - marker.size());
    return v;
}

bool startsWith (const std::string& s, const char* prefix) { return s.rfind (prefix, 0) == 0; }

bool isWholeNumber (const std::string& s)
{
    const size_t start = startsWith (s, "-") ? 1 : 0;
    return s.size() > start && std::all_of (s.begin() + (long) start, s.end(), [] (char c) { return c >= '0' && c <= '9'; });
}

bool isNumber (const std::string& s)
{
    if (s.empty() || ! (s[0] == '-' || (s[0] >= '0' && s[0] <= '9'))) return false;
    char* end = nullptr;
    std::strtod (s.c_str(), &end);
    return end == s.c_str() + s.size();
}
} // namespace

Preset Preset::parse (const std::string& bytes)
{
    if (! startsWith (bytes, "/")) throw Error ("Not a Moog One preset");
    if (bytes.back() != '\n') throw Error ("The preset looks cut short");

    Preset p;
    for (size_t pos = 0; pos < bytes.size();)
    {
        const size_t end = bytes.find ('\n', pos), space = bytes.find (' ', pos);
        if (bytes[pos] != '/' || space == std::string::npos || space > end)
            throw Error ("Unrecognized preset line " + std::to_string (p.lines.size() + 1));
        Line line { bytes.substr (pos, space - pos), bytes.substr (space + 1, end - space - 1) };
        if (! p.index.emplace (line.key, p.lines.size()).second) throw Error ("Repeated preset key " + line.key);
        p.lines.push_back (std::move (line));
        pos = end + 1;
    }
    if (! p.has ("/meta/name") || ! p.has ("/p/version")) throw Error ("Not a Moog One preset (no name or version)");
    return p;
}

std::string Preset::serialize() const
{
    std::string out;
    for (const auto& l : lines) { out += l.key; out += ' '; out += l.value; out += '\n'; }
    return out;
}

std::optional<std::string> Preset::raw (const std::string& key) const
{
    const auto it = index.find (key);
    if (it == index.end()) return std::nullopt;
    return withoutMarker (lines[it->second].value);
}

juce::String Preset::text (const std::string& key) const
{
    const auto v = raw (key);
    return v ? unquote (*v) : juce::String();
}

double Preset::number (const std::string& key) const
{
    const auto v = raw (key);
    return v ? std::strtod (v->c_str(), nullptr) : 0.0;
}

Preset::Line& Preset::at (const std::string& key)
{
    const auto it = index.find (key);
    if (it == index.end()) throw Error ("Unknown parameter " + key);
    return lines[it->second];
}

void Preset::setText (const std::string& key, const juce::String& value)
{
    auto& line = at (key);
    if (! startsWith (line.value, "\"")) throw Error (key + " is not text");
    // How the One escapes quotes and non-ASCII characters is unknown, so refuse them.
    for (auto c : value)
        if (c < 0x20 || c > 0x7e || c == '"' || c == '\\')
            throw Error ("Use plain letters, numbers and symbols, without double quotes or backslashes");
    line.value = "\"" + value.toStdString() + "\"";
}

void Preset::setNumber (const std::string& key, double value)
{
    auto& line = at (key);
    const auto old = withoutMarker (line.value);
    if (! isNumber (old)) throw Error (key + " is not a number");
    if (! std::isfinite (value)) throw Error ("Invalid number for " + key);
    if (isWholeNumber (old))
    {
        if (value != std::floor (value)) throw Error (key + " needs a whole number");
        line.value = std::to_string ((long long) value);
    }
    else
    {
        // Firmware 2 writes 20 decimals, older firmware the shortest form. Keep to the file's style.
        const auto point = old.find ('.');
        if (point != std::string::npos && old.size() - point == 21)
        {
            char buf[400];
            std::snprintf (buf, sizeof buf, "%.20f", (double) (float) value);
            line.value = buf;
        }
        else line.value = formatNumber (value);
    }
}

std::string Preset::soundText() const
{
    std::vector<std::string> kept;
    for (const auto& l : lines)
        if (! startsWith (l.key, "/meta/") && ! startsWith (l.key, "/p/panel_focus/"))
            kept.push_back (l.key + ' ' + withoutMarker (l.value) + '\n');
    std::sort (kept.begin(), kept.end());
    std::string out;
    for (const auto& k : kept) out += k;
    return out;
}

std::vector<Change> Preset::diff (const Preset& a, const Preset& b)
{
    std::vector<Change> out;
    for (const auto& l : a.lines)
    {
        auto left = a.raw (l.key), right = b.raw (l.key);
        if (left != right) out.push_back ({ l.key, left, right });
    }
    for (const auto& l : b.lines)
        if (! a.has (l.key)) out.push_back ({ l.key, std::nullopt, b.raw (l.key) });
    return out;
}

juce::String unquote (const std::string& raw)
{
    auto s = juce::CharPointer_UTF8::isValidString (raw.data(), (int) raw.size())
                 ? juce::String::fromUTF8 (raw.data(), (int) raw.size())
                 : juce::String (juce::CharPointer_ASCII ("(unreadable text)"));
    if (s.length() < 2 || ! s.startsWithChar ('"') || ! s.endsWithChar ('"')) return s;
    if (s.containsChar ('\\'))
    {
        const auto v = juce::JSON::fromString (s);
        if (v.isString()) return v.toString();
    }
    return s.substring (1, s.length() - 1);
}

std::string formatNumber (double value)
{
    const double v = (double) (float) value;
    if (v == 0.0) return "0.0";

    // Shortest digits that read back as the same number, up to the 16 the One writes.
    char buf[40];
    for (int precision = 0; precision < 16; ++precision)
    {
        std::snprintf (buf, sizeof buf, "%.*e", precision, v);
        if (std::strtod (buf, nullptr) == v) break;
    }
    std::string s (buf);
    const auto e = s.find ('e');
    const int exponent = std::atoi (s.c_str() + e + 1);
    const std::string sign = v < 0 ? "-" : "";
    std::string digits;
    for (char c : s.substr (0, e)) if (c >= '0' && c <= '9') digits += c;
    while (digits.size() > 1 && digits.back() == '0') digits.pop_back();

    if (exponent < -6)
        return sign + digits.substr (0, 1) + (digits.size() > 1 ? "." + digits.substr (1) : "") + "e" + std::to_string (exponent);
    if (exponent < 0) return sign + "0." + std::string ((size_t) (-exponent - 1), '0') + digits;
    const size_t whole = (size_t) exponent + 1;
    if (digits.size() <= whole) return sign + digits + std::string (whole - digits.size(), '0') + ".0";
    return sign + digits.substr (0, whole) + "." + digits.substr (whole);
}
} // namespace m1p
