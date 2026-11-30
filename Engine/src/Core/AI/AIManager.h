#pragma once

#include "Core/Base/Base.h"
#include "AIProvider.h"
#include "AIAuth.h"
#include "Providers/ApiKeyProvider.h"
#include <memory>
#include <string>
#include <vector>
#include <functional>
#include <queue>
#include <mutex>

namespace Conqueror
{
    class Scene;
}

namespace Conqueror::AI
{
    class CQ_API AIManager
    {
    public:
        static AIManager& Get();

        void Init();
        void Shutdown();

        // Etkin sağlayıcı: seçilen eklentinin modeli ya da kullanıcının API anahtarıyla bağlanan sağlayıcı
        AIProvider* GetProvider();
        bool IsLoggedIn() const;

        // 267: kullanıcının kendi API anahtarı. Anahtar arka planda sağlayıcının model listesiyle doğrulanır; başarılıysa kaydedilir
        enum class ConnectState { Idle, Connecting, Failed };
        void ConnectApi(ApiVendor vendor, const std::string& apiKey, const std::string& baseUrl = "");
        ConnectState GetConnectState() const { return m_ConnectState; }
        ApiKeyProvider* GetApiProvider() { return m_Provider.get(); }
        void Logout();

        // Eklentilerin (Claude Code, Antigravity ... indirilebilir eklentiler) sağlayıcıları: yalnız aynı paneldeki model seçicide
        // ayrı bir grup olarak görünür, ayrı panel açmaz. Ücretlendirme eklentinin kendi hesabındadır
        struct ExtensionProvider { std::string Name; std::unique_ptr<AIProvider> Provider; };
        void RegisterExtensionProvider(const std::string& name, std::unique_ptr<AIProvider> provider);
        void UnregisterExtensionProvider(const std::string& name);
        const std::vector<ExtensionProvider>& GetExtensionProviders() const { return m_Extensions; }
        // source -1: API sağlayıcısı, 0..: eklenti sırası
        void SelectModel(int source, const std::string& model);
        int GetActiveSource() const { return m_ActiveSource; }

        void SendUserMessage(Scene* activeScene, const std::string& message, std::function<void(const std::string& response)> onComplete);
        void Update();
        
        const std::vector<ChatMessage>& GetHistory() const { return m_History; }
        void ClearHistory();

        const std::vector<std::string>& GetToolLogs() const { return m_ToolLogs; }
        const std::string& GetLastAuthMessage() const { return m_LastAuthMessage; }

    private:
        AIManager() = default;
        ~AIManager() = default;

        void SaveApiSettings();

        std::unique_ptr<ApiKeyProvider> m_Provider;
        std::vector<ExtensionProvider> m_Extensions;
        int m_ActiveSource = -1;
        ConnectState m_ConnectState = ConnectState::Idle;
        std::vector<ChatMessage> m_History;
        std::vector<std::string> m_ToolLogs;
        std::string m_LastAuthMessage;
        bool m_Initialized = false;

        std::mutex m_QueueMutex;
        std::queue<std::function<void()>> m_MainThreadQueue;
    };
}
