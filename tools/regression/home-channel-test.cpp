#define CEMUX_ALLY_DOUBLE_SHOT_TUNED
#include "CafePadHomeStream.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace gamepad::home_stream;
void Check(bool passed, const char* reason) { if (!passed) throw std::runtime_error(reason); }

int wmain(int argc, wchar_t** argv)
{
    try
    {
        if (argc == 3 && std::wstring_view(argv[1]) == L"--child")
        {
            auto channel = Attach(argv[2], false);
            Check(channel && channel->view->requested.load() == 7, "helper could not attach to the activated owner channel");
            std::vector<std::uint8_t> frame(gamepad::drh_record::PictureBytes, 109);
            std::array<std::int16_t, Shared::AudioSamples> audio;
            audio.fill(1024);
            Check(channel->view->Write(frame), "helper could not publish the native frame");
            channel->view->WriteAudio(audio, true);
            return 0;
        }
        const auto base = L"Local\\DoubleShot-home-route-check-" + std::to_wstring(GetCurrentProcessId());
        {
            auto broken = Attach(base + L"-before", true);
            Check(broken != nullptr, "could not create control channel");
            broken = Attach(base + L"-before", true);
            Check(!broken && !Attach(base + L"-before", false), "old duplicate-create failure was not reproduced");
        }
        const auto name = base + L"-after";
        auto channel = Attach(name, true);
        Check(channel != nullptr, "could not create repaired channel");
        Route(channel, 7);
        wchar_t executable[32768]{};
        Check(GetModuleFileNameW(nullptr, executable, 32768) != 0, "could not locate test executable");
        std::wstring command = L"\"" + std::wstring(executable) + L"\" --child \"" + name + L"\"";
        STARTUPINFOW startup{sizeof(startup)};
        startup.dwFlags = STARTF_USESHOWWINDOW; startup.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION child{};
        Check(CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &child), "could not start isolated helper check");
        CloseHandle(child.hThread);
        const auto wait = WaitForSingleObject(child.hProcess, 15000);
        DWORD code = 1;
        GetExitCodeProcess(child.hProcess, &code); CloseHandle(child.hProcess);
        Check(wait == WAIT_OBJECT_0 && code == 0, "isolated helper check failed");
        std::vector<std::uint8_t> frame(gamepad::drh_record::PictureBytes);
        std::array<std::int16_t, Shared::AudioSamples> audio{};
        Check(channel->view->Read(frame) && std::all_of(frame.begin(), frame.end(), [](auto n) { return n == 109; }), "native frame did not reach the owner");
        Check(channel->view->ReadAudio(audio) && std::all_of(audio.begin(), audio.end(), [](auto n) { return n == 1024; }), "native audio did not reach the owner");
        Check(channel->view->drcNonzero.load() == 1, "native DRC audio metadata missing");
        Check(channel->view->Write(frame), "could not stage previous activation");
        Route(channel, 8);
        Check(!channel->view->Read(frame), "old HOME frame survived a new activation");
        Route({}, 0);
        Check(!channel->view->requested.load(), "resume did not stop the old HOME stream");
        std::cout << "PASS duplicate creation reproduced; single-create cross-process frame/audio transfer, activation changes and resume isolation\n";
        return 0;
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
