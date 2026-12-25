#include "MaterialGraphNames.h"

#include <algorithm>
#include <array>

namespace reality::assetmeta
{

namespace
{

constexpr std::array<std::string_view, 76> kReserved{
    "asm",       "auto",      "bool",        "break",       "case",       "catch",      "cbuffer",     "centroid",
    "char",      "class",     "column_major", "compile",    "const",      "continue",   "default",     "delete",
    "discard",   "do",        "double",      "else",        "enum",       "explicit",   "export",      "extern",
    "false",     "float",     "for",         "friend",      "goto",       "groupshared", "half",       "if",
    "in",        "inline",    "inout",       "int",         "interface",  "line",       "lineadj",     "linear",
    "long",      "matrix",    "namespace",   "new",         "operator",   "out",        "packoffset",  "point",
    "precise",   "private",   "protected",   "public",      "register",   "return",     "row_major",   "sample",
    "sampler",   "short",     "signed",      "sizeof",      "static",     "struct",     "switch",      "tbuffer",
    "template",  "texture",   "this",        "triangle",    "true",       "typedef",    "uint",        "uniform",
    "union",     "unsigned",  "vector",      "void",
};

bool IsLetter(char character) noexcept
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') || character == '_';
}

bool IsDigit(char character) noexcept
{
    return character >= '0' && character <= '9';
}

// float3, int4x4, bool2...
bool IsVectorType(std::string_view name) noexcept
{
    for (const std::string_view scalar : {std::string_view("float"), std::string_view("half"), std::string_view("int"),
                                          std::string_view("uint"), std::string_view("bool"),
                                          std::string_view("double")})
    {
        if (name.starts_with(scalar))
        {
            const std::string_view rest = name.substr(scalar.size());
            if ((rest.size() == 1 && IsDigit(rest[0])) ||
                (rest.size() == 3 && IsDigit(rest[0]) && rest[1] == 'x' && IsDigit(rest[2])))
            {
                return true;
            }
        }
    }
    return false;
}

} // namespace

bool MaterialGraphNames::IsValid(std::string_view name) noexcept
{
    return !name.empty() && IsLetter(name.front()) &&
           std::all_of(name.begin(), name.end(), [](char c) { return IsLetter(c) || IsDigit(c); }) &&
           std::find(kReserved.begin(), kReserved.end(), name) == kReserved.end() && !IsVectorType(name) &&
           name != "MaterialTexture" && name != "MaterialParameters";
}

} // namespace reality::assetmeta
