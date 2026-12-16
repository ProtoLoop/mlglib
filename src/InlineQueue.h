#pragma once

#include "Log.h"

/// A std::queue-like container in which capacity is fixed at compile time,
/// does not grow, and can contain non-copyable and non-movable types.
/// Implements a circular buffer internally to manage the fixed-size queue.
template<typename T, size_t N>
// NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
class InlineQueue
{
    static_assert(N > 0, "InlineQueue must have a capacity > 0");
public:
    using size_type = size_t;
    using value_type = T;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init, modernize-use-equals-default)
    InlineQueue() {}

    ~InlineQueue() { clear(); }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
    constexpr InlineQueue(const InlineQueue& other)
    {
        for(auto index = other.Start(); index != other.End(); ++index)
        {
            const T& t = *other.AsPointer(*index);
            push(t);
        }
    }

    template<size_t M>
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
    explicit constexpr InlineQueue(const InlineQueue<T, M>& other)
    {
        static_assert(M <= N, "Cannot construct InlineQueue from a larger InlineQueue");

        for(auto index = other.Start(); index != other.End(); ++index)
        {
            const T& t = *other.AsPointer(*index);
            push(t);
        }
    }

    InlineQueue& operator=(const InlineQueue& other)
    {
        if(this != &other)
        {
            clear();

            for(auto index = other.Start(); index != other.End(); ++index)
            {
                const T& t = *other.AsPointer(*index);
                push(t);
            }
        }
        return *this;
    }

    template<size_t M>
    requires(M != N)
    constexpr InlineQueue& operator=(const InlineQueue<T, M>& other)
    {
        static_assert(M < N, "Cannot construct InlineQueue from a larger InlineQueue");

        clear();

        for(auto index = other.Start(); index != other.End(); ++index)
        {
            const T& t = *other.AsPointer(*index);
            push(t);
        }

        return *this;
    }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
    constexpr InlineQueue(InlineQueue&& other) noexcept
    {
        for(auto index = other.Start(); index != other.End(); ++index)
        {
            T& t = *other.AsPointer(*index);
            push(std::move(t));
        }
    }

    constexpr InlineQueue& operator=(InlineQueue&& other) noexcept
    {
        if(this != &other)
        {
            clear();

            for(auto index = other.Start(); index != other.End(); ++index)
            {
                T& t = *other.AsPointer(*index);
                push(std::move(t));
            }
        }
        return *this;
    }

    void push(const T& value)
    {
        MLG_ABORTIF(m_Size >= N, "Exceeded InlineQueue capacity");
        std::construct_at(Next(), value);
        ++m_Size;
    }

    void push(T&& value)
    {
        MLG_ABORTIF(m_Size >= N, "Exceeded InlineQueue capacity");
        std::construct_at(Next(), std::move(value));
        ++m_Size;
    }

    template<typename... Args>
    reference emplace(Args&&... args)
    {
        MLG_ABORTIF(m_Size >= N, "Exceeded InlineQueue capacity");
        T* ptr = Next();
        std::construct_at(ptr, std::forward<Args>(args)...);
        ++m_Size;
        return *ptr;
    }

    constexpr size_t capacity() const { return N; }
    constexpr size_t max_size() const { return N; }
    size_t size() const { return m_Size; }
    bool empty() const { return m_Size == 0; }
    bool full() const { return m_Size == N; }
    void clear()
    {
        for(auto index = Start(); index != End(); ++index)
        {
            std::destroy_at(AsPointer(*index));
        }
        m_Back = N;
        m_Size = 0;
    }

    reference front()
    {
        MLG_ABORTIF(empty(), "InlineQueue is empty");
        return *AsPointer(Front());
    }

    const_reference front() const
    {
        MLG_ABORTIF(empty(), "InlineQueue is empty");
        return *AsPointer(Front());
    }

    reference back()
    {
        MLG_ABORTIF(empty(), "InlineQueue is empty");
        return *AsPointer(m_Back);
    }

    const_reference back() const
    {
        MLG_ABORTIF(empty(), "InlineQueue is empty");
        return *AsPointer(m_Back);
    }

    void pop()
    {
        MLG_ABORTIF(empty(), "InlineQueue is empty");
        std::destroy_at(&front());
        --m_Size;
    }

private:
    template<typename U, size_t M>
    friend class InlineQueue;

    struct Index
    {
        explicit Index(const size_t size, const size_t front, const size_t index)
            : m_Size(size)
            , m_Front(front)
            , m_Index(index)
        {
        }

        Index& operator++()
        {
            MLG_ABORTIF(m_Index >= m_Size, "Index out of bounds");
            ++m_Index;
            return *this;
        }

        Index operator++(int)
        {
            Index temp = *this;
            ++(*this);
            return temp;
        }

        size_t operator*() const { return (m_Front + m_Index) % N; }

        friend bool operator==(const Index& lhs, const Index& rhs) = default;
        friend bool operator!=(const Index& lhs, const Index& rhs) = default;

    private:
        size_t m_Size;
        size_t m_Front{0};
        size_t m_Index{0};
    };

    Index Start() const { return Index(m_Size, Front(), 0); }

    Index End() const { return Index(m_Size, Front(), m_Size); }

    pointer Next()
    {
        m_Back = (m_Back + 1) % N;

        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        pointer ptr = AsPointer(m_Back);

        return ptr;
    }

    pointer AsPointer(const size_t index)
    {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return reinterpret_cast<T*>(&m_Storage[(sizeof(T) * index)]);
    }

    const_pointer AsPointer(const size_t index) const
    {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return reinterpret_cast<const T*>(&m_Storage[(sizeof(T) * index)]);
    }

    size_t Front() const { return (m_Back + N - m_Size + 1) % N; }

    union
    {
        alignas(alignof(T)) std::byte m_Storage[sizeof(T) * N];
        T m_DebugElements[N]; // Only for viewing in the debugger.
    };

    size_t m_Back{ N };
    size_t m_Size{};
};