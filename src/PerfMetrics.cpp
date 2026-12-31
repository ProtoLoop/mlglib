#define MLG_LOGGER_NAME "PERF"

#include "PerfMetrics.h"

#include "Log.h"

#include <SDL3/SDL_thread.h>
#include <SDL3/SDL_timer.h>

namespace
{

double
ToSeconds(const uint64_t ticks)
{
    return static_cast<double>(ticks) / static_cast<double>(SDL_GetPerformanceFrequency());
}

} // namespace

namespace perf
{

PerfGroup::PerfGroup(const std::string_view name)
    : m_Name(name),
      m_Parent(GetOrCreateRoot())
{
    m_Parent->m_Children.push_back(this);
}

PerfGroup::PerfGroup(const std::string_view name, PerfGroup& parent)
    : m_Name(name),
      m_Parent(&parent)
{
    m_Parent->m_Children.push_back(this);
}

PerfGroup::PerfGroup(const std::string_view name, const RootTag&)
    : m_Name(name),
      m_Parent(nullptr)
{
}

PerfGroup::~PerfGroup()
{
    MLG_ABORTIF(!m_Children.empty(), "PerfGroup has children during destruction");
    MLG_ABORTIF(!m_Counters.empty(), "PerfGroup has counters during destruction");
    MLG_ABORTIF(!m_Timers.empty(), "PerfGroup has timers during destruction");

    if(m_Parent)
    {
        m_Parent->m_Children.erase(this);
    }
}

void
PerfGroup::GetFullName(FullName& fullName) const
{
    fullName.clear();

    if(&GetRoot() == this)
    {
        return;
    }

    if(m_Parent && &GetRoot() != m_Parent)
    {
        m_Parent->GetFullName(fullName);
        fullName.Append(".");
    }

    fullName.Append(GetName());
}

perf::PerfGroup*
PerfGroup::GetOrCreateRoot()
{
    static thread_local perf::PerfGroup* root = new perf::PerfGroup("*", perf::PerfGroup::RootTag{});
    return root;
}

const PerfGroup&
PerfGroup::GetRoot()
{
    return *GetOrCreateRoot();
}

Accumulator::Accumulator()
    : m_ThreadId(SDL_GetCurrentThreadID())
{
    Accumulator::m_Accumulators.push_back(this);
}

Accumulator::~Accumulator()
{
    MLG_ABORTIF(m_ThreadId != SDL_GetCurrentThreadID(), "Accumulator destroyed from a different thread");

    Accumulator::m_Accumulators.erase(this);
}

void
Accumulator::Sample()
{
    m_LastVal = m_Value;
    if(m_SampleCount == 0 || m_LastVal < m_MinVal)
    {
        m_MinVal = m_LastVal;
    }
    m_MaxVal = std::max(m_MaxVal, m_LastVal);
    m_Ema = ((m_Ema * (kSampleWindowSize - 1)) + m_LastVal) * invSampleWindowSize;
    ++m_SampleCount;
    m_Value = 0;
}
void
Accumulator::Reset()
{
    m_Value = m_LastVal = m_MinVal = m_MaxVal = m_Ema = 0;
    m_SampleCount = 0;
}

Counter::Counter(const std::string_view name, PerfGroup& group)
    : m_Name(name),
      m_Group(&group)
{
    group.m_Counters.push_back(this);
}

Counter::~Counter()
{
    if(m_Group)
    {
        m_Group->m_Counters.erase(this);
    }
}

void
Counter::GetFullName(FullName& fullName) const
{
    fullName.clear();

    if(m_Group)
    {
        m_Group->GetFullName(fullName);
    }

    fullName.Append(".").Append(GetName());
}

Timer::Timer(const std::string_view name, PerfGroup& group)
    : m_Name(name),
      m_Group(&group)
{
    group.m_Timers.push_back(this);
}

Timer::~Timer()
{
    if(m_Group)
    {
        m_Group->m_Timers.erase(this);
    }
}

void
Timer::GetFullName(FullName& fullName) const
{
    fullName.clear();

    if(m_Group)
    {
        m_Group->GetFullName(fullName);
    }

    fullName.Append(".").Append(GetName());
}

ScopedTimer::ScopedTimer(Timer& t)
    : m_Timer(t),
      m_Parent(current),
      m_Start(SDL_GetPerformanceCounter())
{
    current = this;
}

ScopedTimer::~ScopedTimer() noexcept
{
    const auto elapsed = SDL_GetPerformanceCounter() - m_Start;

    MLG_ASSERT(current == this);
    current = m_Parent;
    if(m_Parent)
    {
        m_Parent->m_ChildTime += elapsed;
    }

    const double elapsedSeconds = ToSeconds(elapsed);

    m_Timer.m_Inclusive.IncrementBy(elapsedSeconds);
    m_Timer.m_Exclusive.IncrementBy(elapsedSeconds - ToSeconds(m_ChildTime));
}

void
LogCounters()
{
    perf::ForEachTimer(perf::PerfGroup::GetRoot(),
        [&](const perf::Timer& timer)
        {
            perf::FullName fullName;
            timer.GetFullName(fullName);
            constexpr double kMsPerSecond = 1000.0;
            MLG_INFO("{}: {} ms",
                fullName.c_str(),
                timer.GetInclusiveSeconds().GetAverage() * kMsPerSecond);
        });

    perf::ForEachCounter(perf::PerfGroup::GetRoot(),
        [&](const perf::Counter& counter)
        {
            perf::FullName fullName;
            counter.GetFullName(fullName);
        MLG_INFO("{}: {:.3f}", fullName.c_str(), counter.GetLast());
        });
}
} // namespace perf