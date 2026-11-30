#pragma once

#include "Core/Base/Base.h"
#include <string>
#include <vector>

namespace Conqueror::AI
{
    // Küçük JSON okuyucu / yazıcı yardımcıları (AI sağlayıcılarının yanıtları ve MCP sunucusunun JSON-RPC iletileri için)
    struct CQ_API JsonValue
    {
        enum class Type { Null, Bool, Number, String, Array, Object };
        Type Kind = Type::Null;
        bool Bool = false;
        double Number = 0.0;
        std::string String;
        std::vector<JsonValue> Array;
        // Nesne: anahtar ve değer ayrı dizilerde (std::pair<string, JsonValue> clang'da eksik tür hatası veriyor)
        std::vector<std::string> ObjectKeys;
        std::vector<JsonValue> ObjectValues;

        bool IsNull() const { return Kind == Type::Null; }
        bool IsString() const { return Kind == Type::String; }
        bool IsObject() const { return Kind == Type::Object; }
        bool IsArray() const { return Kind == Type::Array; }
        // Nesnede anahtar (yoksa nullptr)
        const JsonValue* Get(const std::string& key) const;
        // "a.b.0.c" biçiminde yol (sayı = dizi indisi)
        const JsonValue* Path(const std::string& path) const;
        std::string GetString(const std::string& key, const std::string& fallback = "") const;
    };

    class CQ_API Json
    {
    public:
        // Başarısızsa false; error ilk hatanın yeri
        static bool Parse(const std::string& text, JsonValue& out, std::string* error = nullptr);
        static std::string Escape(const std::string& s);       // tırnaksız kaçışlı içerik
        static std::string Quote(const std::string& s) { return "\"" + Escape(s) + "\""; }
        static std::string Serialize(const JsonValue& v);
    };
}
