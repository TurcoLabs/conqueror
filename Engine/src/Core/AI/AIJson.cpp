#include "AIJson.h"
#include <cstdlib>
#include <cstdio>
#include <cmath>

namespace Conqueror::AI
{
    namespace
    {
        struct Parser
        {
            const std::string& S;
            size_t I = 0;
            std::string Error;
            int Depth = 0;

            explicit Parser(const std::string& s) : S(s) {}

            void SkipWs()
            {
                while (I < S.size() && (S[I] == ' ' || S[I] == '\t' || S[I] == '\n' || S[I] == '\r'))
                    ++I;
            }

            bool Fail(const char* what)
            {
                if (Error.empty())
                    Error = std::string(what) + " at " + std::to_string(I);
                return false;
            }

            static void AppendUtf8(std::string& out, uint32_t cp)
            {
                if (cp < 0x80) out += (char)cp;
                else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
                else if (cp < 0x10000) { out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
                else { out += (char)(0xF0 | (cp >> 18)); out += (char)(0x80 | ((cp >> 12) & 0x3F)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
            }

            bool Hex4(uint32_t& v)
            {
                if (I + 4 > S.size()) return Fail("short \\u escape");
                v = 0;
                for (int k = 0; k < 4; ++k)
                {
                    const char c = S[I++];
                    v <<= 4;
                    if (c >= '0' && c <= '9') v |= (uint32_t)(c - '0');
                    else if (c >= 'a' && c <= 'f') v |= (uint32_t)(c - 'a' + 10);
                    else if (c >= 'A' && c <= 'F') v |= (uint32_t)(c - 'A' + 10);
                    else return Fail("bad \\u escape");
                }
                return true;
            }

            bool ParseString(std::string& out)
            {
                if (I >= S.size() || S[I] != '"') return Fail("expected string");
                ++I;
                while (I < S.size())
                {
                    const char c = S[I++];
                    if (c == '"') return true;
                    if (c != '\\') { out += c; continue; }
                    if (I >= S.size()) break;
                    const char e = S[I++];
                    switch (e)
                    {
                        case '"': out += '"'; break;
                        case '\\': out += '\\'; break;
                        case '/': out += '/'; break;
                        case 'b': out += '\b'; break;
                        case 'f': out += '\f'; break;
                        case 'n': out += '\n'; break;
                        case 'r': out += '\r'; break;
                        case 't': out += '\t'; break;
                        case 'u':
                        {
                            uint32_t cp = 0;
                            if (!Hex4(cp)) return false;
                            if (cp >= 0xD800 && cp <= 0xDBFF && I + 6 <= S.size() && S[I] == '\\' && S[I + 1] == 'u')
                            {
                                I += 2;
                                uint32_t lo = 0;
                                if (!Hex4(lo)) return false;
                                if (lo >= 0xDC00 && lo <= 0xDFFF)
                                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                                else
                                {
                                    AppendUtf8(out, 0xFFFD);
                                    cp = lo;
                                }
                            }
                            AppendUtf8(out, cp);
                            break;
                        }
                        default: return Fail("bad escape");
                    }
                }
                return Fail("unterminated string");
            }

            bool ParseValue(JsonValue& v)
            {
                if (++Depth > 256) return Fail("nesting too deep");
                SkipWs();
                if (I >= S.size()) return Fail("unexpected end");
                const char c = S[I];
                bool ok = true;
                if (c == '{')
                {
                    v.Kind = JsonValue::Type::Object;
                    ++I;
                    SkipWs();
                    if (I < S.size() && S[I] == '}') { ++I; --Depth; return true; }
                    while (ok)
                    {
                        SkipWs();
                        std::string key;
                        if (!ParseString(key)) return false;
                        SkipWs();
                        if (I >= S.size() || S[I] != ':') return Fail("expected ':'");
                        ++I;
                        JsonValue child;
                        if (!ParseValue(child)) return false;
                        v.ObjectKeys.push_back(std::move(key));
                        v.ObjectValues.push_back(std::move(child));
                        SkipWs();
                        if (I < S.size() && S[I] == ',') { ++I; continue; }
                        if (I < S.size() && S[I] == '}') { ++I; break; }
                        return Fail("expected ',' or '}'");
                    }
                }
                else if (c == '[')
                {
                    v.Kind = JsonValue::Type::Array;
                    ++I;
                    SkipWs();
                    if (I < S.size() && S[I] == ']') { ++I; --Depth; return true; }
                    while (true)
                    {
                        JsonValue child;
                        if (!ParseValue(child)) return false;
                        v.Array.push_back(std::move(child));
                        SkipWs();
                        if (I < S.size() && S[I] == ',') { ++I; continue; }
                        if (I < S.size() && S[I] == ']') { ++I; break; }
                        return Fail("expected ',' or ']'");
                    }
                }
                else if (c == '"')
                {
                    v.Kind = JsonValue::Type::String;
                    ok = ParseString(v.String);
                }
                else if (S.compare(I, 4, "true") == 0) { v.Kind = JsonValue::Type::Bool; v.Bool = true; I += 4; }
                else if (S.compare(I, 5, "false") == 0) { v.Kind = JsonValue::Type::Bool; v.Bool = false; I += 5; }
                else if (S.compare(I, 4, "null") == 0) { v.Kind = JsonValue::Type::Null; I += 4; }
                else if (c == '-' || (c >= '0' && c <= '9'))
                {
                    const char* begin = S.c_str() + I;
                    char* end = nullptr;
                    v.Kind = JsonValue::Type::Number;
                    v.Number = std::strtod(begin, &end);
                    if (end == begin) return Fail("bad number");
                    I += (size_t)(end - begin);
                }
                else
                    return Fail("unexpected character");
                --Depth;
                return ok;
            }
        };

        void SerializeInto(const JsonValue& v, std::string& out)
        {
            switch (v.Kind)
            {
                case JsonValue::Type::Null: out += "null"; break;
                case JsonValue::Type::Bool: out += v.Bool ? "true" : "false"; break;
                case JsonValue::Type::Number:
                {
                    if (std::isfinite(v.Number) && v.Number == std::floor(v.Number) && std::fabs(v.Number) < 1e15)
                        out += std::to_string((long long)v.Number);
                    else
                    {
                        char buf[64];
                        std::snprintf(buf, sizeof(buf), "%.17g", std::isfinite(v.Number) ? v.Number : 0.0);
                        out += buf;
                    }
                    break;
                }
                case JsonValue::Type::String: out += Json::Quote(v.String); break;
                case JsonValue::Type::Array:
                {
                    out += '[';
                    for (size_t i = 0; i < v.Array.size(); ++i)
                    {
                        if (i) out += ',';
                        SerializeInto(v.Array[i], out);
                    }
                    out += ']';
                    break;
                }
                case JsonValue::Type::Object:
                {
                    out += '{';
                    for (size_t i = 0; i < v.ObjectKeys.size(); ++i)
                    {
                        if (i) out += ',';
                        out += Json::Quote(v.ObjectKeys[i]);
                        out += ':';
                        SerializeInto(v.ObjectValues[i], out);
                    }
                    out += '}';
                    break;
                }
            }
        }
    }

    const JsonValue* JsonValue::Get(const std::string& key) const
    {
        if (Kind != Type::Object) return nullptr;
        for (size_t i = 0; i < ObjectKeys.size(); ++i)
            if (ObjectKeys[i] == key) return &ObjectValues[i];
        return nullptr;
    }

    const JsonValue* JsonValue::Path(const std::string& path) const
    {
        const JsonValue* cur = this;
        size_t start = 0;
        while (cur && start <= path.size())
        {
            size_t dot = path.find('.', start);
            const std::string part = path.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
            if (!part.empty())
            {
                if (cur->Kind == Type::Array && part.find_first_not_of("0123456789") == std::string::npos)
                {
                    const size_t idx = (size_t)std::strtoul(part.c_str(), nullptr, 10);
                    cur = idx < cur->Array.size() ? &cur->Array[idx] : nullptr;
                }
                else
                    cur = cur->Get(part);
            }
            if (dot == std::string::npos) break;
            start = dot + 1;
        }
        return cur;
    }

    std::string JsonValue::GetString(const std::string& key, const std::string& fallback) const
    {
        const JsonValue* v = Get(key);
        return v && v->Kind == Type::String ? v->String : fallback;
    }

    bool Json::Parse(const std::string& text, JsonValue& out, std::string* error)
    {
        Parser p(text);
        out = JsonValue{};
        if (!p.ParseValue(out))
        {
            if (error) *error = p.Error;
            return false;
        }
        p.SkipWs();
        if (p.I != text.size())
        {
            if (error) *error = "trailing characters at " + std::to_string(p.I);
            return false;
        }
        return true;
    }

    std::string Json::Escape(const std::string& s)
    {
        std::string out;
        out.reserve(s.size() + 8);
        for (unsigned char c : s)
        {
            switch (c)
            {
                case '"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                case '\b': out += "\\b"; break;
                case '\f': out += "\\f"; break;
                default:
                    if (c < 0x20)
                    {
                        char buf[8];
                        std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                        out += buf;
                    }
                    else
                        out += (char)c;
            }
        }
        return out;
    }

    std::string Json::Serialize(const JsonValue& v)
    {
        std::string out;
        SerializeInto(v, out);
        return out;
    }
}
