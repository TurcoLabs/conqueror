#pragma once

#include "Core/Base/Base.h"
#include <string>
#include <filesystem>

namespace Conqueror::AI
{
    struct AIAuthCredentials
    {
        std::string Mode;               // "api": kullanıcının kendi API anahtarı (267); "subscription" ileride
        std::string ProviderName;       // API sağlayıcısının kimliği (anthropic, openai, gemini, openai-compatible)
        std::string ApiKey;
        std::string BaseUrl;            // OpenAI uyumlu uç nokta
        std::string SelectedModel;
        bool IsLoggedIn = false;
    };

    class CQ_API AIAuth
    {
    public:
        static void SaveCredentials(const AIAuthCredentials& creds);
        static AIAuthCredentials LoadCredentials();
        static std::filesystem::path GetAuthFilePath();
        static void ClearCredentials();
    };
}
