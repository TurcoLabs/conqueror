#pragma once

#include "../AIProvider.h"
#include <mutex>
#include <string>
#include <vector>

namespace Conqueror::AI
{
    // 267: "Claude Code" eklentisinin sağlayıcısı. Kullanıcının kendi kurduğu, değiştirilmemiş Claude Code programını (claude) yazdırma
    // kipinde çalıştırır (--print --output-format stream-json); giriş ve ücretlendirme kullanıcının kendi Claude hesabındadır, motor hiçbir
    // kimlik bilgisi görmez. Claude Code sahneyi editörün MCP sunucusu üzerinden düzenler (yalnız o sunucunun araçlarına ve okuma
    // araçlarına izin verilir). Eklenti etkinken AI panelinin model seçicisinde ayrı bir grup olarak görünür
    class CQ_API ClaudeCodeProvider : public AIProvider
    {
    public:
        bool Authenticate(const std::string&) override { return true; }
        bool IsAuthenticated() const override { return true; }
        std::string GetApiKey() const override { return std::string(); }

        std::string SendChat(const std::vector<ChatMessage>& messages, const std::vector<ToolDefinition>& tools,
                             StreamingCallback streamCb = nullptr) override;

        std::string GetProviderName() const override { return "Claude Code"; }
        std::vector<std::string> GetAvailableModels() const override { return { "default", "opus", "sonnet", "fable", "haiku" }; }
        void SetSelectedModel(const std::string& model) override;
        std::string GetSelectedModel() const override;
        void Logout() override;

    private:
        mutable std::mutex m_Mutex;
        std::string m_Model = "default";
        std::string m_SessionId;   // sohbet Claude Code'un kendi oturumunda sürer (--resume)
    };
}
