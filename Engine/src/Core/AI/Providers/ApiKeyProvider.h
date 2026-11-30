#pragma once

#include "../AIProvider.h"
#include <string>
#include <vector>
#include <mutex>
#include <unordered_map>

namespace Conqueror::AI
{
    // 267: kullanıcının kendi API anahtarıyla çalışan sağlayıcı (AI panelindeki "API key" seçeneği). Anahtar yalnız kullanıcının
    // makinesinde durur (~/.conqueror_engine, 0600) ve istekler doğrudan sağlayıcıya gider; ücretlendirme kullanıcının kendi hesabındadır
    enum class ApiVendor
    {
        Anthropic,          // Claude (api.anthropic.com, Messages API)
        OpenAI,             // api.openai.com, Chat Completions
        Gemini,             // Google AI Studio (generativelanguage.googleapis.com)
        OpenAICompatible    // OpenAI uyumlu herhangi bir uç nokta (OpenRouter, Groq, yerel LM Studio / Ollama ...)
    };

    const char* ApiVendorId(ApiVendor vendor);           // kayıt dosyasındaki ad ("anthropic" ...)
    const char* ApiVendorDisplayName(ApiVendor vendor);  // arayüzdeki ad
    bool ApiVendorFromId(const std::string& id, ApiVendor& out);

    class CQ_API ApiKeyProvider : public AIProvider
    {
    public:
        ApiKeyProvider(ApiVendor vendor, std::string baseUrl = "");
        ~ApiKeyProvider() override = default;

        bool Authenticate(const std::string& apiKey) override;
        bool IsAuthenticated() const override { return !m_ApiKey.empty(); }
        std::string GetApiKey() const override { return m_ApiKey; }

        std::string SendChat(const std::vector<ChatMessage>& messages,
                             const std::vector<ToolDefinition>& tools,
                             StreamingCallback streamCb = nullptr) override;

        std::string GetProviderName() const override { return ApiVendorDisplayName(m_Vendor); }
        std::vector<std::string> GetAvailableModels() const override;
        void SetSelectedModel(const std::string& model) override;
        std::string GetSelectedModel() const override;
        void Logout() override;

        ApiVendor GetVendor() const { return m_Vendor; }
        const std::string& GetBaseUrl() const { return m_BaseUrl; }

        // Anahtarı sağlayıcının model listesiyle doğrular (ağ isteği; arka planda çağrılır). Başarısızsa hata metni döner
        bool Verify(std::string& error);

    private:
        std::string ApiRoot() const;
        void Headers(std::unordered_map<std::string, std::string>& h) const;

        ApiVendor m_Vendor;
        std::string m_BaseUrl;
        std::string m_ApiKey;
        mutable std::mutex m_Mutex;
        std::vector<std::string> m_Models;
        std::string m_SelectedModel;
    };
}
