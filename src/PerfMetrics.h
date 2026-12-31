#pragma once

#include "InlineString.h"
#include "inlist.h"

#include <string_view>

namespace perf
{

class PerfGroup;

constexpr size_t kMaxFullNameLen = 1023;
using FullName = InlineString<kMaxFullNameLen>;

/// Accumulator class for tracking performance metrics.
/// Must be created and destroyed from the same thread.
class Accumulator
{
public:
    static constexpr uint64_t kSampleWindowSize = 16;
    static constexpr double invSampleWindowSize = 1.0 / static_cast<double>(kSampleWindowSize);

    Accumulator();
    ~Accumulator();
    Accumulator(const Accumulator&) = delete;
    Accumulator& operator=(const Accumulator&) = delete;
    Accumulator(Accumulator&&) = delete;
    Accumulator& operator=(Accumulator&&) = delete;

    /// Increment the accumulator by the specified value.
    void IncrementBy(const double value) { m_Value += value; }

    /// Decrement the accumulator by the specified value.
    void DecrementBy(const double value) { m_Value -= value; }

    /// Set the accumulator to the specified value.
    void Set(const double value) { m_Value = value; }

    /// Sample the current value and update statistics.
    /// Clears the current value and updates the last, min, max, and EMA statistics.
    void Sample();

    /// Reset the accumulator to its initial state.
    void Reset();

    /// Get the current value of the accumulator.
    double GetCurrent() const { return m_Value; }
    /// Get the last sampled value.
    double GetLast() const { return m_LastVal; }
    /// Get the minimum sampled value.
    double GetMin() const { return m_MinVal; }
    /// Get the maximum sampled value.
    double GetMax() const { return m_MaxVal; }
    /// Get the exponentially weighted moving average of the sampled values.
    double GetAverage() const { return m_Ema; }

private:

    inlist_node<Accumulator> m_Node;

    using AccumList = inlist<Accumulator, &Accumulator::m_Node>;

    static inline thread_local AccumList m_Accumulators;

    double m_Value{ 0 };
    double m_LastVal{ 0 };
    double m_MinVal{ 0 };
    double m_MaxVal{ 0 };
    uint64_t m_SampleCount{ 0 };
    double m_Ema{ 0 };

    uint64_t m_ThreadId;

    friend void Sample();
    friend void Reset();
};

/// Counter class for tracking discrete performance metrics.
class Counter
{
    constexpr static size_t kMaxNameLen = 63;

public:
    using Name = InlineString<kMaxNameLen>;

    Counter(const std::string_view name, PerfGroup& group);
    Counter() = delete;
    ~Counter();
    Counter(const Counter&) = delete;
    Counter& operator=(const Counter&) = delete;
    Counter(Counter&&) = delete;
    Counter& operator=(Counter&&) = delete;

    /// Get the name of the counter.
    const Name& GetName() const { return m_Name; }

    /// Get the full hierarchical name of the counter.
    void GetFullName(FullName& fullName) const;

    /// Increment the counter by 1.
    void Increment()
    {
        m_Accum.IncrementBy(1.0);
    }

    /// Decrement the counter by 1.
    void Decrement()
    {
        m_Accum.DecrementBy(1.0);
    }

    /// Increment the counter by the specified value.
    template<typename T>
    void IncrementBy(const T value)
    {
        static_assert(std::is_arithmetic_v<T>, "Invalid counter type");
        m_Accum.IncrementBy(static_cast<double>(value));
    }

    /// Decrement the counter by the specified value.
    template<typename T>
    void DecrementBy(const T value)
    {
        static_assert(std::is_arithmetic_v<T>, "Invalid counter type");
        m_Accum.DecrementBy(static_cast<double>(value));
    }

    /// Set the counter to the specified value.
    template<typename T>
    void Set(const T value)
    {
        static_assert(std::is_arithmetic_v<T>, "Invalid counter type");
        m_Accum.Set(static_cast<double>(value));
    }

    /// Get the current value of the counter.
    double GetCurrent() const { return m_Accum.GetCurrent(); }
    /// Get the last sampled value.
    double GetLast() const { return m_Accum.GetLast(); }
    /// Get the minimum sampled value.
    double GetMin() const { return m_Accum.GetMin(); }
    /// Get the maximum sampled value.
    double GetMax() const { return m_Accum.GetMax(); }
    /// Get the exponentially weighted moving average of the sampled values.
    double GetAverage() const { return m_Accum.GetAverage(); }

private:
    friend PerfGroup;

    Name m_Name;
    PerfGroup* m_Group;
    inlist_node<Counter> m_ListNode;
    Accumulator m_Accum;
};

/// Timer class for tracking performance timings.
class Timer
{
    constexpr static size_t kMaxNameLen = 63;

public:
    using Name = InlineString<kMaxNameLen>;

    Timer(const std::string_view name, PerfGroup& group);
    Timer() = delete;
    ~Timer();
    Timer(const Timer&) = delete;
    Timer& operator=(const Timer&) = delete;
    Timer(Timer&&) = delete;
    Timer& operator=(Timer&&) = delete;

    /// Get the name of the timer.
    const Name& GetName() const { return m_Name; }

    /// Get the full hierarchical name of the timer.
    void GetFullName(FullName& fullName) const;

    /// Returns the accumulated inclusive time in seconds.
    /// Inclusive time includes the time spent in child timers as well.
    const Accumulator& GetInclusiveSeconds() const { return m_Inclusive; }
    /// Returns the accumulated exclusive time in seconds.
    /// Exclusive time excludes the time spent in child timers.
    const Accumulator& GetExclusiveSeconds() const { return m_Exclusive; }

private:
    friend class ScopedTimer;
    friend PerfGroup;

    Name m_Name;
    PerfGroup* m_Group;
    inlist_node<Timer> m_ListNode;
    Accumulator m_Inclusive;
    Accumulator m_Exclusive;
};

/// Organizes performance counters and timers into a hierarchical structure.
/// Groups must outlive all counters, timers, and subgroups that belong to them.
class PerfGroup
{
    constexpr static size_t kMaxNameLen = 63;

    inlist_node<PerfGroup> m_ListNode;

public:
    using Name = InlineString<kMaxNameLen>;
    using GroupList = inlist<PerfGroup, &PerfGroup::m_ListNode>;
    using CounterList = inlist<Counter, &Counter::m_ListNode>;
    using TimerList = inlist<Timer, &Timer::m_ListNode>;

    PerfGroup() = delete;
    ~PerfGroup();
    PerfGroup(const PerfGroup&) = delete;
    PerfGroup& operator=(const PerfGroup&) = delete;
    PerfGroup(PerfGroup&&) = delete;
    PerfGroup& operator=(PerfGroup&&) = delete;

    /// Construct a performance group with the given name as a root-level group.
    explicit PerfGroup(const std::string_view name);

    /// Construct a performance group with the given name as a child of the specified parent group.
    PerfGroup(const std::string_view name, PerfGroup& parent);

    /// Get the name of the performance group.
    const Name& GetName() const { return m_Name; }

    /// Get the full hierarchical name of the group.
    void GetFullName(FullName& fullName) const;

    /// Get the root performance group for the current thread.
    /// Concurrent access to groups and counters from different threads is
    /// not supported.
    static const PerfGroup& GetRoot();

    /// Get the child performance groups.
    const GroupList& GetChildren() const { return m_Children; }
    /// Get the counters in this performance group.
    const CounterList& GetCounters() const { return m_Counters; }
    /// Get the timers in this performance group.
    const TimerList& GetTimers() const { return m_Timers; }

private:
    friend Counter;
    friend Timer;

    struct RootTag
    {
    };

    PerfGroup(const std::string_view name, const RootTag&);

    static PerfGroup* GetOrCreateRoot();

    Name m_Name;
    PerfGroup* m_Parent;

    GroupList m_Children;
    CounterList m_Counters;
    TimerList m_Timers;
};

/// Scoped timer that measures the duration of a code block and updates the associated Timer.
/// Example usage:
/// {
///     perf::Timer myTimer("My Timer", myGroup);
///     {
///         perf::ScopedTimer timerScope(myTimer);
///         // Code to measure goes here.
///     }
/// }
class ScopedTimer
{
public:
    explicit ScopedTimer(Timer& t);
    ~ScopedTimer();
    ScopedTimer(const ScopedTimer&) = delete;
    ScopedTimer& operator=(const ScopedTimer&) = delete;
    ScopedTimer(ScopedTimer&&) = delete;
    ScopedTimer& operator=(ScopedTimer&&) = delete;

private:
    static inline thread_local ScopedTimer* current{ nullptr };

    Timer& m_Timer;
    ScopedTimer* m_Parent{ nullptr };
    uint64_t m_Start;
    uint64_t m_ChildTime = 0;
};

/// Sample all accumulators.
/// This updates the statistics for each accumulator based on its current value.
/// Then it clears the current value of the accumulator.
/// Must be called from the same thread that created the accumulators.
/// Samples only accumulators created in the thread from which Sample() is called.
inline void
Sample()
{
    for(auto& a : Accumulator::m_Accumulators)
    {
        a.Sample();
    }
}

/// Reset all accumulators.
/// Must be called from the same thread that created the accumulators.
/// Resets only accumulators created in the thread from which Reset() is called.
inline void
Reset()
{
    for(auto& a : Accumulator::m_Accumulators)
    {
        a.Reset();
    }
}

/// Apply a function to each counter in the given performance group and its children.
/// The function should accept a single argument of type `const Counter&`.
/// Callbacks must not add or remove metrics or groups during traversal.
template<typename F>
inline void ForEachCounter(const PerfGroup& group, const F& func)
{
    for(const auto& counter : group.GetCounters())
    {
        func(counter);
    }

    for(const auto& child : group.GetChildren())
    {
        ForEachCounter(child, func);
    }
}

/// Apply a function to each timer in the given performance group and its children.
/// The function should accept a single argument of type `const Timer&`.
/// Callbacks must not add or remove metrics or groups during traversal.
template<typename F>
inline void ForEachTimer(const PerfGroup& group, const F& func)
{
    for(const auto& timer : group.GetTimers())
    {
        func(timer);
    }

    for(const auto& child : group.GetChildren())
    {
        ForEachTimer(child, func);
    }
}

/// Log all counters and timers.
void LogCounters();

} // namespace perf

/// Macros for defining performance groups, counters, and timers.
/// Example usage:
/// MLG_PERF_GROUP("My Group", myGroup);
/// MLG_PERF_COUNTER("My Counter", myCounter, myGroup);
/// MLG_PERF_TIMER("My Timer", myTimer, myGroup);

#define MLG_PERF_GROUP(name, declName, ...)                                                        \
    /* NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables) */                       \
    perf::PerfGroup declName(name __VA_OPT__(, __VA_ARGS__))
#define MLG_PERF_COUNTER(name, declName, group)                                                    \
    /* NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables) */                       \
    perf::Counter declName(name, group)
#define MLG_PERF_TIMER(name, declName, group)                                                      \
    /* NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables) */                       \
    perf::Timer declName(name, group)

#define MLG_PERF_SCOPE_CAT_1(a, b) a##b
#define MLG_PERF_SCOPE_CAT(a, b) MLG_PERF_SCOPE_CAT_1(a, b)

/// Create a scoped timer for the given timer.
/// The timer will start when the scope is entered and stop when the scope is exited.
#define MLG_PERF_SCOPE(timer) const perf::ScopedTimer MLG_PERF_SCOPE_CAT(_timer_, __LINE__)(timer)