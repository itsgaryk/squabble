#pragma once
// Tolerant reader for the XML-like text files Quarrel ships (levels and
// LittlePeople animations). The game parsed them with Frank Vanden Berghen's
// lenient XMLParser (XMLNode::openFileHelper at 0x821f8790), so this accepts
// what that library accepts in practice: "<?QUARRELLITTLEPERSONDATA ...>"
// declarations without the closing '?', spaces around '=' ("R ="), and
// attribute values in single or double quotes.
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace squabble::importer::xml {

struct Element {
    std::string name;
    std::vector<std::pair<std::string, std::string>> attributes;
    std::vector<Element> children;
    int line = 0;

    // Attribute value, or nullptr when absent. Names compare exactly.
    const std::string* attribute(std::string_view key) const;
    // First child with this name, or nullptr.
    const Element* child(std::string_view key) const;
};

struct Document {
    std::string declaration;  // name of the leading <?NAME ...?> (e.g. "QUARRELLEVELDATA")
    std::vector<std::pair<std::string, std::string>> declarationAttributes;
    Element root;
};

// Parses `text`. On failure returns false and sets `error` ("line N: ...").
bool Parse(std::string_view text, Document& doc, std::string& error);

}  // namespace squabble::importer::xml
