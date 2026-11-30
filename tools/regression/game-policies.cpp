#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <stdexcept>
#include "Cafe/HobbitDirectMapLight.h"
#include "Cafe/HW/Latte/Core/MiiClearTracking.h"
#include "Cafe/NbaMoviePublish.h"
#include "Cafe/NbaMovieResumeTime.h"
#include "Cafe/NbaNativeRowDispatch.h"
#include "Cafe/WatchDogsVisibility.h"
#include "Cafe/ZombiIntroDecode.h"
#include "Cafe/OS/libs/gx2/ZombiSwapSubmission.h"
#include "Cafe/HW/Latte/Renderer/OpenGL/RevelationsShaderScheduling.h"
#include "Cafe/HW/Latte/Renderer/Vulkan/RevelationsPipelineReuse.h"

unsigned checks = 0;
void Check(bool passed, const char* reason) { ++checks; if (!passed) throw std::runtime_error(reason); }
int main()
{
    try
    {
        using namespace HobbitDirectMapLight;
        Check(IsTarget(0x000500001016a700ULL, 0, 0xfa868d52, "hobbit", 0xad4603b3), "Hobbit scope");
        Check(!IsTarget(0x000500001016a700ULL, 1, 0xfa868d52, "hobbit", 0xad4603b3), "Hobbit version guard");
        Check(MatchesTrack(135, "DynamicLightDesc.LightDescription70Anim", 0x3370, 1, 0x341a, 537), "Hobbit track");
        Filter light;
        Check(light.Apply(1, 0, 0.2f) == 0.2f, "Hobbit first sample");
        auto value = light.Apply(1, 1, 0.3f);
        Check(value > 0.2f && value < 0.21f, "Hobbit animation smoothing");
        for (unsigned i = 0; i < 1000; ++i) Check(light.Apply(1, 1, 0.19f) == value, "Hobbit draw-count independence");
        Check(light.Apply(1, -1, 0.27f) == 0.27f, "Hobbit time reset");
        Check(light.Apply(1, 2, 0.5f) == 0.5f && !light.initialized, "Hobbit unrelated sample untouched");
        Check(MiiClearTracking::NeedsFreshBaseline(0x000500101004a100ULL, 50, 0xdfe380d3, 0x1a, 128, 256, 1, 128, 1, 4), "Mii scratch baseline");
        Check(!MiiClearTracking::NeedsFreshBaseline(0x000500101004a100ULL, 50, 0xdfe380d3, 0x1a, 127, 256, 1, 128, 1, 4), "Mii dimensions guard");
        Check(NbaMoviePublish::IsTarget(0x000500001010da00ULL, 32, 0xef62d66e, "nba_clean_opt", 0xc58efab6), "NBA scope");
        Check(NbaMoviePublish::UseFullFrame(1024, 576, 0, 1) && !NbaMoviePublish::UseFullFrame(1024, 576, 0, 0), "NBA publication mode");
        auto calls = NbaNativeRowDispatch::Calls;
        std::sort(calls.begin(), calls.end());
        Check(std::adjacent_find(calls.begin(), calls.end()) == calls.end(), "NBA row calls unique");
        NbaMovieResumeTime::Recovery clock;
        clock.NoteMovie(0x1000); clock.Suspend(1000000);
        auto resume = clock.FirstUpdate(0x1000, 0xfffffff0, 1000000 + 0xf2ccULL * 2000, true);
        Check(resume.resumed && resume.corrected && !resume.delta, "NBA impossible HOME interval");
        auto normal = clock.FirstUpdate(0x1000, 33, 200000000, true);
        Check(!normal.resumed && normal.delta == 33, "NBA ordinary updates unchanged");
        clock.Suspend(1000000);
        normal = clock.FirstUpdate(0x1000, 33, 1000000 + 0xf2ccULL * 2000, true);
        Check(normal.resumed && !normal.corrected && normal.delta == 33, "NBA no ordinary interval clamp");
        auto words = WatchDogsVisibility::Expected;
        Check(WatchDogsVisibility::Matches(0x0005000010142000ULL, 0, 0x95fd128b, words), "Watch Dogs signature");
        words[3] ^= 1;
        Check(!WatchDogsVisibility::Matches(0x0005000010142000ULL, 0, 0x95fd128b, words), "Watch Dogs instruction guard");
        ZombiIntroDecode::BeginStartup();
        for (unsigned i = 0; i < 32; ++i) Check(ZombiIntroDecode::TakeStartupSwap(), "Zombi intro bound");
        Check(!ZombiIntroDecode::TakeStartupSwap() && !ZombiIntroDecode::IsStartupPending(), "Zombi startup must end");
        Check(ZombiSwapSubmission::QueueLimit(true) == 1 && ZombiSwapSubmission::QueueLimit(false) == 5, "Zombi gameplay queue unchanged");
        Check(ZombiSwapSubmission::ShouldFlush(0x000500001010dd00ULL, 32, 0x577202f4, true, false, true, 7, 0), "Zombi backlog");
        Check(!ZombiSwapSubmission::ShouldFlush(0x000500001010dd00ULL, 32, 0x577202f4, true, true, true, 7, 0), "Zombi display-list guard");
        constexpr auto title = 0x000500001012cf00ULL;
        Check(RevelationsShaderScheduling::Matches(title, 16, 0xefa75829), "RE scope");
        Check(RevelationsShaderScheduling::LateBinaryLookup(false, true, false, title, 16, 0xefa75829), "RE runtime preparation");
        Check(!RevelationsShaderScheduling::LateBinaryLookup(false, true, true, title, 16, 0xefa75829), "RE custom-shader guard");
        Check(RevelationsShaderScheduling::SelectReady(3, [](int i) { return i == 2; }) == 2, "RE ready work selection");
        Check(RevelationsShaderScheduling::SelectReady(3, [](int) { return false; }) == 0, "RE blocking fallback retained");
        std::array<int, 4> shaders{};
        RevelationsShaderScheduling::StageBatch<int> stages;
        Check(stages.Add(&shaders[0]) && stages.Add(&shaders[0]) && stages.Count() == 1, "RE stage deduplication");
        Check(stages.Add(&shaders[1]) && stages.Add(&shaders[2]) && !stages.Add(&shaders[3]), "RE bounded preparation");
        unsigned finished = 0; stages.Flush([&](int*) { ++finished; });
        Check(finished == 3 && stages.Count() == 0, "RE queued stages finished, not skipped");
        RevelationsPipelineReuse::Claims claims;
        Check(claims.Observe({1, 2}) && !claims.Observe({1, 2}), "RE duplicate pipeline claim");
        claims.Failed({1, 2}); Check(claims.Observe({1, 2}), "RE failed pipeline retry");
        claims.Reset(); Check(claims.Snapshot().records == 0, "RE title reset");
        for (std::uint64_t i = 0; i < 1000; ++i)
        {
            Check(!HobbitDirectMapLight::IsTarget(i, 0, 0xfa868d52, "hobbit", 0xad4603b3), "Hobbit leaked to another title");
            Check(!NbaMoviePublish::IsTarget(i, 32, 0xef62d66e, "nba_clean_opt", 0xc58efab6), "NBA leaked to another title");
            Check(!WatchDogsVisibility::Matches(i, 0, 0x95fd128b, WatchDogsVisibility::Expected), "Watch Dogs leaked to another title");
            Check(!ZombiIntroDecode::IsTarget(i, 32, 0x577202f4), "Zombi leaked to another title");
            Check(!RevelationsPipelineReuse::Matches(true, i, 16, 0xefa75829), "RE leaked to another title");
        }
        std::cout << "PASS " << checks << " production-policy checks: Mii, animated Hobbit workaround, NBA publication/HOME timing, Watch Dogs, ZombiU, RE preparation and title isolation\n";
        return 0;
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
