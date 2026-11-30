#pragma once

#include "Core/Base/Base.h"
#include <functional>
#include <string>
#include <vector>

namespace Conqueror
{
    // Kabuk kullanmadan alt süreç: argümanlar olduğu gibi geçer (kabuk açılımı / enjeksiyon yok), standart girdiye veri yazılır,
    // standart çıktı parça parça okunur, standart hata atılır. curl (WebClient) ve AI eklentilerinin komut satırı araçları için
    class CQ_API ChildProcess
    {
    public:
        // argv[0] PATH'te aranır. Başlatılamazsa false (started = false); çıkış kodu exitCode'a yazılır
        static bool Run(const std::vector<std::string>& argv, const std::string& stdinData, const std::string& workingDirectory,
                        const std::function<void(const char* data, size_t size)>& onStdout, int* exitCode = nullptr);
    };
}
