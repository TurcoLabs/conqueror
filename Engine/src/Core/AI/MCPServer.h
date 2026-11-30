#pragma once

#include "Core/Base/Base.h"
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace Conqueror
{
    class Scene;
}

namespace Conqueror::AI
{
    // 267: editörün MCP sunucusu (Model Context Protocol, "Streamable HTTP" taşıması). Dış ajanlar (Claude Code, Antigravity, Copilot ...)
    // editörün AI araçlarını (nesne oluşturma, bileşen ekleme, ışık / malzeme / fizik ayarı, sahne listesi ...) bu sunucu üzerinden çağırır.
    // Yalnız 127.0.0.1'de dinler; her istek ~/.conqueror_engine/mcp_token içindeki rastgele jetonu (Authorization: Bearer) taşımalıdır,
    // tarayıcıdan gelen (Origin'i yerel olmayan) istekler reddedilir. Araçlar editörün ana iş parçacığında çalışır (Pump)
    class CQ_API MCPServer
    {
    public:
        static MCPServer& Get();

        bool Start(uint16_t port, std::string& error);
        void Stop();
        bool IsRunning() const { return m_Running.load(); }
        uint16_t GetPort() const { return m_Port; }
        const std::string& GetToken();
        std::string GetEndpoint() const;
        // Claude Code'a eklemek için komut (claude mcp add ...)
        std::string GetClaudeCodeCommand();

        // Kalıcı ayar (açık mı, kapı): ~/.conqueror_engine/mcp.json
        void LoadSettings(bool& enabled, uint16_t& port);
        void SaveSettings(bool enabled, uint16_t port);

        // Ana iş parçacığında her karede: bekleyen araç çağrılarını etkin sahnede çalıştırır
        void Pump(Scene* activeScene);
        uint64_t GetCallCount() const { return m_Calls.load(); }

        static constexpr uint16_t DefaultPort = 47821;

    private:
        MCPServer() = default;
        ~MCPServer();
        void Loop();
        void HandleClient(int fd);
        std::string HandleMessage(const std::string& body, int& status);
        std::string RunOnMainThread(const std::string& tool, const std::string& args, bool& timedOut);

        struct PendingCall
        {
            std::string Tool, Args;
            std::promise<std::string> Result;
        };

        std::atomic<bool> m_Running{ false };
        std::atomic<bool> m_StopRequested{ false };
        std::atomic<uint64_t> m_Calls{ 0 };
        int m_ListenFd = -1;
        void* m_Socket = nullptr;   // TCPSocket (başlıkta ağ türleri görünmesin)
        uint16_t m_Port = DefaultPort;
        std::thread m_Thread;
        std::string m_Token;
        std::mutex m_QueueMutex;
        std::deque<std::shared_ptr<PendingCall>> m_Queue;
    };
}
