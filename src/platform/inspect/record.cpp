// The printed record of TOOL-AA-001 §2: text for a person, JSON as the
// interface's record (schema `kSchemaVersion`, R5), and the diff of two
// saved JSON records. Concurrency: none; pure functions.
//
// The JSON reader accepts the JSON this file writes and the general syntax
// around it (objects, arrays, strings with escapes, numbers, literals); it
// is not a validating parser for other documents.

#include <cerrno>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <tuple>

#include "kds/platform/inspect/readers.hpp"

namespace kds::platform::inspect {

namespace {

void AppendJsonString(std::string& out, std::string_view s) {
    out += '"';
    for (const char ch : s) {
        switch (ch) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\t': out += "\\t"; break;
            case '\r': out += "\\r"; break;
            default:
                if (static_cast<unsigned char>(ch) < 0x20) {
                    char esc[8];
                    std::snprintf(esc, sizeof esc, "\\u%04x", static_cast<unsigned char>(ch));
                    out += esc;
                } else {
                    out += ch;
                }
        }
    }
    out += '"';
}

std::string ValueText(const Fact& f) {
    switch (f.status) {
        case FactStatus::kRead: return f.unit.empty() ? f.value : f.value + " " + f.unit;
        case FactStatus::kRefused: return "refused " + ErrnoName(f.err);
        default: return std::string(StatusName(f.status));
    }
}

// ---- a small JSON reader ----

struct JsonValue {
    enum class Type { kNull, kBool, kNumber, kString, kArray, kObject } type = Type::kNull;
    bool b = false;
    std::string text;  // a number's or a string's text
    std::vector<JsonValue> items;
    std::vector<std::pair<std::string, JsonValue>> members;

    const JsonValue* Get(std::string_view key) const {
        for (const auto& [k, v] : members) {
            if (k == key) return &v;
        }
        return nullptr;
    }
};

class JsonReader {
public:
    explicit JsonReader(std::string_view text) : s_(text) {}

    bool ReadDocument(JsonValue* out) {
        if (!Value(out, 0)) return false;
        Space();
        return pos_ == s_.size();
    }
    std::size_t pos() const { return pos_; }

private:
    // Deeper than any record this file writes (3) by a margin; a bound so a
    // hostile file cannot exhaust the stack.
    static constexpr int kMaxDepth = 32;

    void Space() {
        while (pos_ < s_.size() && (s_[pos_] == ' ' || s_[pos_] == '\n' || s_[pos_] == '\t' || s_[pos_] == '\r')) ++pos_;
    }
    bool Literal(std::string_view word) {
        if (s_.substr(pos_, word.size()) != word) return false;
        pos_ += word.size();
        return true;
    }
    bool String(std::string* out) {
        if (pos_ >= s_.size() || s_[pos_] != '"') return false;
        ++pos_;
        while (pos_ < s_.size() && s_[pos_] != '"') {
            char ch = s_[pos_++];
            if (ch == '\\') {
                if (pos_ >= s_.size()) return false;
                const char e = s_[pos_++];
                switch (e) {
                    case 'n': ch = '\n'; break;
                    case 't': ch = '\t'; break;
                    case 'r': ch = '\r'; break;
                    case 'b': ch = '\b'; break;
                    case 'f': ch = '\f'; break;
                    case 'u': {
                        unsigned code = 0;
                        if (pos_ + 4 > s_.size() || std::sscanf(std::string(s_.substr(pos_, 4)).c_str(), "%4x", &code) != 1) return false;
                        pos_ += 4;
                        if (code >= 0x80) return false;  // the writer escapes control bytes only
                        ch = static_cast<char>(code);
                        break;
                    }
                    default: ch = e;  // '"', '\\', '/'
                }
            }
            *out += ch;
        }
        if (pos_ >= s_.size()) return false;
        ++pos_;
        return true;
    }
    bool Value(JsonValue* out, int depth) {
        if (depth > kMaxDepth) return false;
        Space();
        if (pos_ >= s_.size()) return false;
        const char ch = s_[pos_];
        if (ch == '"') {
            out->type = JsonValue::Type::kString;
            return String(&out->text);
        }
        if (ch == '{' || ch == '[') {
            const bool object = ch == '{';
            out->type = object ? JsonValue::Type::kObject : JsonValue::Type::kArray;
            ++pos_;
            Space();
            if (pos_ < s_.size() && s_[pos_] == (object ? '}' : ']')) {
                ++pos_;
                return true;
            }
            for (;;) {
                JsonValue v;
                if (object) {
                    std::string key;
                    Space();
                    if (!String(&key)) return false;
                    Space();
                    if (!Literal(":") || !Value(&v, depth + 1)) return false;
                    out->members.emplace_back(std::move(key), std::move(v));
                } else {
                    if (!Value(&v, depth + 1)) return false;
                    out->items.push_back(std::move(v));
                }
                Space();
                if (Literal(",")) continue;
                return Literal(object ? "}" : "]");
            }
        }
        if (Literal("true")) {
            out->type = JsonValue::Type::kBool;
            out->b = true;
            return true;
        }
        if (Literal("false")) {
            out->type = JsonValue::Type::kBool;
            return true;
        }
        if (Literal("null")) return true;
        const std::size_t start = pos_;
        while (pos_ < s_.size() && (std::isdigit(static_cast<unsigned char>(s_[pos_])) || s_[pos_] == '-' ||
                                    s_[pos_] == '+' || s_[pos_] == '.' || s_[pos_] == 'e' || s_[pos_] == 'E')) {
            ++pos_;
        }
        if (pos_ == start) return false;
        out->type = JsonValue::Type::kNumber;
        out->text = std::string(s_.substr(start, pos_ - start));
        return true;
    }

    std::string_view s_;
    std::size_t pos_ = 0;
};

const std::string* StringMember(const JsonValue& v, std::string_view key) {
    const JsonValue* m = v.Get(key);
    return m != nullptr && m->type == JsonValue::Type::kString ? &m->text : nullptr;
}

}  // namespace

std::string FormatText(const std::vector<Fact>& facts) {
    std::string out;
    for (const Fact& f : facts) {
        out += f.name + " [" + f.layer + "] " + (f.status == FactStatus::kRead ? "= " : "") + ValueText(f) +
               "  <- " + f.source;
        if (!f.note.empty()) out += "  (" + f.note + ")";
        out += '\n';
    }
    return out;
}

std::string FormatJson(std::string_view command, const std::vector<Fact>& facts) {
    std::string out = "{\"schema\": " + std::to_string(kSchemaVersion) + ", \"command\": ";
    AppendJsonString(out, command);
    out += ", \"facts\": [";
    bool first = true;
    for (const Fact& f : facts) {
        out += first ? "\n  {" : ",\n  {";
        first = false;
        out += "\"name\": ";
        AppendJsonString(out, f.name);
        out += ", \"layer\": ";
        AppendJsonString(out, f.layer);
        out += ", \"source\": ";
        AppendJsonString(out, f.source);
        out += ", \"status\": ";
        AppendJsonString(out, StatusName(f.status));
        out += ", \"errno\": ";
        if (f.status == FactStatus::kRefused) {
            AppendJsonString(out, ErrnoName(f.err));
        } else {
            out += "null";
        }
        out += ", \"kind\": ";
        AppendJsonString(out, KindName(f.kind));
        out += ", \"value\": ";
        if (f.status != FactStatus::kRead) {
            out += "null";
        } else if (f.kind == ValueKind::kBool || f.kind == ValueKind::kInt) {
            out += f.value;
        } else {
            AppendJsonString(out, f.value);
        }
        out += ", \"unit\": ";
        AppendJsonString(out, f.unit);
        out += ", \"note\": ";
        AppendJsonString(out, f.note);
        out += '}';
    }
    out += "\n]}\n";
    return out;
}

bool ParseJson(std::string_view text, std::vector<Fact>* facts, std::string* error) {
    JsonValue doc;
    JsonReader reader(text);
    if (!reader.ReadDocument(&doc) || doc.type != JsonValue::Type::kObject) {
        *error = "not a JSON object (byte " + std::to_string(reader.pos()) + ")";
        return false;
    }
    const JsonValue* schema = doc.Get("schema");
    if (schema == nullptr || schema->type != JsonValue::Type::kNumber ||
        schema->text != std::to_string(kSchemaVersion)) {
        *error = "schema is not " + std::to_string(kSchemaVersion);
        return false;
    }
    const JsonValue* list = doc.Get("facts");
    if (list == nullptr || list->type != JsonValue::Type::kArray) {
        *error = "no facts array";
        return false;
    }
    facts->clear();
    for (std::size_t i = 0; i < list->items.size(); ++i) {
        const JsonValue& item = list->items[i];
        const std::string where = "fact " + std::to_string(i);
        Fact f;
        const std::string* name = StringMember(item, "name");
        const std::string* layer = StringMember(item, "layer");
        const std::string* source = StringMember(item, "source");
        const std::string* status = StringMember(item, "status");
        const std::string* kind = StringMember(item, "kind");
        if (name == nullptr || layer == nullptr || source == nullptr || status == nullptr || kind == nullptr ||
            !ParseStatusName(*status, &f.status) || !ParseKindName(*kind, &f.kind)) {
            *error = where + ": name, layer, source, status or kind missing or unknown";
            return false;
        }
        f.name = *name;
        f.layer = *layer;
        f.source = *source;
        if (f.status == FactStatus::kRefused) {
            const std::string* err = StringMember(item, "errno");
            if (err == nullptr) {
                *error = where + ": refused without an errno";
                return false;
            }
            if (!ParseErrnoName(*err, &f.err)) {
                *error = where + ": errno " + *err + " is not an errno name";
                return false;
            }
        }
        if (const JsonValue* v = item.Get("value"); v != nullptr && f.status == FactStatus::kRead) {
            f.value = v->type == JsonValue::Type::kBool ? (v->b ? "true" : "false") : v->text;
        }
        if (const std::string* unit = StringMember(item, "unit")) f.unit = *unit;
        if (const std::string* note = StringMember(item, "note")) f.note = *note;
        facts->push_back(std::move(f));
    }
    return true;
}

std::vector<std::string> DiffFacts(const std::vector<Fact>& a, const std::vector<Fact>& b) {
    using Key = std::tuple<std::string, std::string, std::string>;
    const auto index = [](const std::vector<Fact>& facts) {
        std::map<Key, const Fact*> m;
        for (const Fact& f : facts) m.emplace(Key{f.name, f.layer, f.source}, &f);
        return m;
    };
    const auto ia = index(a);
    const auto ib = index(b);
    const auto label = [](const Fact& f) { return f.name + " [" + f.layer + "] <- " + f.source; };
    std::vector<std::string> out;
    for (const auto& [key, fa] : ia) {
        const auto it = ib.find(key);
        if (it == ib.end()) {
            out.push_back("- " + label(*fa) + ": " + ValueText(*fa));
        } else if (fa->status != it->second->status || fa->err != it->second->err ||
                   fa->value != it->second->value) {
            out.push_back("~ " + label(*fa) + ": " + ValueText(*fa) + " -> " + ValueText(*it->second));
        }
    }
    for (const auto& [key, fb] : ib) {
        if (ia.find(key) == ia.end()) out.push_back("+ " + label(*fb) + ": " + ValueText(*fb));
    }
    return out;
}

std::string FormatDiffJson(const std::vector<std::string>& lines) {
    std::string out = "{\"schema\": " + std::to_string(kSchemaVersion) + ", \"command\": \"diff\", \"differences\": [";
    for (std::size_t i = 0; i < lines.size(); ++i) {
        out += i == 0 ? "\n  " : ",\n  ";
        AppendJsonString(out, lines[i]);
    }
    out += "\n]}\n";
    return out;
}

}  // namespace kds::platform::inspect
