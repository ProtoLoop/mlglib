#include "PerfGui.h"

#include "PerfMetrics.h"

#include <imgui.h>

namespace perfgui
{

void
Render()
{
#if defined(NDEBUG)
    constexpr const char* buildType = "Release";
#else
    constexpr const char* buildType = "Debug";
#endif

    constexpr const char* backend = "Dawn";

    auto title = std::format("Counters: {}/{}", buildType, backend);

    ImGui::SetNextWindowSize(ImVec2(0, 0)); // Auto-fit both width and height
    ImGui::Begin(title.c_str());

    constexpr size_t kMaxLabelLength = perf::kMaxFullNameLen + 64;
    using Label = InlineString<kMaxLabelLength>;

    perf::ForEachTimer(perf::PerfGroup::GetRoot(),
        [&](const perf::Timer& timer)
        {
            perf::FullName fullName;
            timer.GetFullName(fullName);
            const auto text = Label::Format("{}: {:.3f} ms",
                fullName.c_str(),
                timer.GetInclusiveSeconds().GetAverage() * 1000.0);
            ImGui::TextUnformatted(text.c_str());
        });

    perf::ForEachCounter(perf::PerfGroup::GetRoot(),
        [&](const perf::Counter& counter)
        {
            perf::FullName fullName;
            counter.GetFullName(fullName);
            const auto text = Label::Format("{}: {:.3f}", fullName.c_str(), counter.GetLast());
            ImGui::TextUnformatted(text.c_str());
        });

    ImGui::End();
}
} // namespace perfgui