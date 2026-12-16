#pragma once

#include "Log.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>

/// A contiguous container whose capacity is chosen either at construction or at compile time and
/// never grows.
///
/// Elements are constructed when inserted.
///
/// Supports types that are neither copyable nor movable (unlike std::vector) through
/// emplace_back().
///
/// Inserting beyond capacity aborts.
///
/// For InlineVector, the capacity is fixed at compile time.
/// For BoundedVector, the capacity is determined at runtime.
///
/// InlineVector
/// =============
/// InlineVector's storage is in-place and its capacity is fixed at compile time.
///
/// For move ctor and move assignment elements are moved individually rather than
/// transferring ownership of storage.
///
/// WARNING: After moving an InlineVector any pointers to the moved-from elements
/// will not be updated to point to the new location of the elements.
///
/// The moved-from storage is still in place so any pointers to it remain valid, but they point to
/// the old location.
///
/// This can be a problem if elements in the container have pointers to other elements within the
/// same container. Elements in the moved-to container will have pointers that point to the old
/// location of the elements. If the moved-from container is destroyed those pointers will become
/// dangling.
///
/// It is best practice to avoid storing pointers to elements in an InlineVector.
/// Store indices instead of raw pointers.
///
/// BoundedVector
/// =============
/// BoundedVector's storage is heap-allocated and determined at runtime.
///
/// For move ctor and move assignment the underlying storage is transferred rather than moving
/// individual elements.
///
/// The moved-from object has its storage set to nullptr, size set to 0, and capacity set to 0.
///
template<typename T, typename Allocator = std::allocator<T>>
class BoundedVector
{
public:
    using size_type = size_t;
    using value_type = T;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;
    using iterator = T*;
    using const_iterator = const T*;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    BoundedVector() = default;

    explicit BoundedVector(const size_t capacity)
        : m_Capacity(capacity)
    {
        EnsureCapacity();
    }

    BoundedVector(const size_t capacity, const Allocator& allocator)
        : m_Allocator(allocator),
          m_Capacity(capacity)
    {
        EnsureCapacity();
    }

    ~BoundedVector() { Destroy(); }

    BoundedVector(const BoundedVector&) = delete;

    BoundedVector& operator=(const BoundedVector&) = delete;

    BoundedVector(BoundedVector&& other) noexcept
        : m_Allocator(std::move(other.m_Allocator)),
          m_Storage(other.m_Storage),
          m_Size(other.m_Size),
          m_Capacity(other.m_Capacity)
    {
        other.m_Storage = nullptr;
        other.m_Size = 0;
        other.m_Capacity = 0;
    }

    BoundedVector& operator=(BoundedVector&& other) noexcept
    {
        if(this != &other)
        {
            Destroy();

            m_Allocator = std::move(other.m_Allocator);
            m_Storage = other.m_Storage;
            m_Size = other.m_Size;
            m_Capacity = other.m_Capacity;
            other.m_Storage = nullptr;
            other.m_Size = 0;
            other.m_Capacity = 0;
        }
        return *this;
    }

    void push_back(const T& value)
    {
        MLG_ABORTIF(size() >= capacity());
        allocator_traits::construct(m_Allocator, AsPointer(m_Size++), value);
    }

    void push_back(T&& value)
    {
        MLG_ABORTIF(size() >= capacity());
        allocator_traits::construct(m_Allocator, AsPointer(m_Size++), std::move(value));
    }

    template<typename... Args>
    T& emplace_back(Args&&... args)
    {
        MLG_ABORTIF(size() >= capacity());
        T* ptr = AsPointer(m_Size++);
        allocator_traits::construct(m_Allocator, ptr, std::forward<Args>(args)...);
        return *ptr;
    }

    template<std::ranges::input_range R>
        requires std::convertible_to<std::ranges::range_reference_t<R>, value_type>
    constexpr void append_range(R&& range)
    {
        std::ranges::copy(std::forward<R>(range), std::back_inserter(*this));
    }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    constexpr iterator erase(const_iterator position) { return erase(position, position + 1); }

    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    constexpr iterator erase(const_iterator first, const_iterator last)
    {
        MLG_ABORTIF(first < cbegin() || last > cend(), "Range out of bounds");
        MLG_ABORTIF(first > last, "Invalid range");

        if(first == last)
        {
            return begin() + (first - cbegin());
        }

        const auto offset = first - cbegin();
        const auto count = last - first;

        iterator destination = begin() + offset;
        iterator newEnd = std::move(begin() + offset + count, end(), destination);

        for(auto it = newEnd; it != end(); ++it)
        {
            allocator_traits::destroy(m_Allocator, it);
        }

        m_Size -= static_cast<size_t>(count);

        return begin() + offset;
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    
    constexpr size_t capacity() const { return m_Capacity; }
    constexpr size_t max_size() const { return m_Capacity; }
    size_t size() const { return m_Size; }
    bool empty() const { return size() == 0; }
    bool full() const { return size() == capacity(); }
    void clear()
    {
        for(T& t : *this)
        {
            allocator_traits::destroy(m_Allocator, &t);
        }

        m_Size = 0;
    }
    
    void pop_back()
    {
        if(!empty())
        {
            allocator_traits::destroy(m_Allocator, AsPointer(--m_Size));
        }
    }

    T& at(const size_t index)
    {
        MLG_ABORTIF(index >= size(), "Index out of bounds");
        return *AsPointer(index);
    }

    const T& at(const size_t index) const
    {
        MLG_ABORTIF(index >= size(), "Index out of bounds");
        return *AsPointer(index);
    }

    T& operator[](const size_t index)
    {
        MLG_ABORTIF(index >= size(), "Index out of bounds");
        return *AsPointer(index);
    }

    const T& operator[](const size_t index) const
    {
        MLG_ABORTIF(index >= size(), "Index out of bounds");
        return *AsPointer(index);
    }

    T& front()
    {
        MLG_ABORTIF(empty(), "Vector is empty");
        return *AsPointer(0);
    }

    const T& front() const
    {
        MLG_ABORTIF(empty(), "Vector is empty");
        return *AsPointer(0);
    }

    T& back()
    {
        MLG_ABORTIF(empty(), "Vector is empty");
        return *AsPointer(size() - 1);
    }

    const T& back() const
    {
        MLG_ABORTIF(empty(), "Vector is empty");
        return *AsPointer(size() - 1);
    }

    iterator begin() { return AsPointer(0); }
    iterator end() { return AsPointer(size()); }
    const_iterator begin() const { return AsPointer(0); }
    const_iterator end() const { return AsPointer(size()); }
    const_iterator cbegin() const { return AsPointer(0); }
    const_iterator cend() const { return AsPointer(size()); }
    reverse_iterator rbegin() { return reverse_iterator(end()); }
    const_reverse_iterator rbegin() const { return const_reverse_iterator(end()); }
    reverse_iterator rend() { return reverse_iterator(begin()); }
    const_reverse_iterator rend() const { return const_reverse_iterator(begin()); }

    const T* data() const { return m_Storage; }
    T* data() { return m_Storage; }

private:
    using allocator_traits = std::allocator_traits<Allocator>;

    void EnsureCapacity()
    {
        if(m_Capacity > 0 && !m_Storage)
        {
            m_Storage = allocator_traits::allocate(m_Allocator, m_Capacity);
        }
    }

    void Destroy()
    {
        clear();
        if(m_Storage)
        {
            allocator_traits::deallocate(m_Allocator, m_Storage, m_Capacity);
            m_Storage = nullptr;
            m_Capacity = 0;
        }
    }

    T* AsPointer(const size_t index)
    {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        return &m_Storage[index];
    }
    const T* AsPointer(const size_t index) const
    {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        return &m_Storage[index];
    }

    Allocator m_Allocator{};

    T* m_Storage{ nullptr };
    size_t m_Size{ 0 };
    size_t m_Capacity{ 0 };
};


template<typename T, size_t N>
// NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
class InlineVector
{
public:
    using size_type = size_t;
    using value_type = T;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;
    using iterator = T*;
    using const_iterator = const T*;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init, modernize-use-equals-default)
    InlineVector() {}

    ~InlineVector() { clear(); }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
    constexpr InlineVector(const InlineVector& other)
    {
        for(const T& t : other)
        {
            std::construct_at(AsPointer(m_Size++), t);
        }
    }

    template<size_t M>
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
    explicit constexpr InlineVector(const InlineVector<T, M>& other)
    {
        static_assert(M <= N, "Cannot construct InlineVector from a larger InlineVector");

        for(const T& t : other)
        {
            std::construct_at(AsPointer(m_Size++), t);
        }
    }

    InlineVector& operator=(const InlineVector& other)
    {
        if(this != &other)
        {
            clear();
            for(const T& t : other)
            {
                std::construct_at(AsPointer(m_Size++), t);
            }
        }
        return *this;
    }

    template<size_t M>
    constexpr InlineVector& operator=(const InlineVector<T, M>& other)
    {
        static_assert(M <= N, "Cannot construct InlineVector from a larger InlineVector");

        if constexpr(M == N)
        {
            // Can only check for self assignment when M==N, otherwise the types are different and
            // self assignment is not possible.
            if(this != &other)
            {
                clear();
                for(const T& t : other)
                {
                    std::construct_at(AsPointer(m_Size++), t);
                }
            }
        }
        else
        {
            clear();
            for(const T& t : other)
            {
                std::construct_at(AsPointer(m_Size++), t);
            }
        }
        return *this;
    }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
    constexpr InlineVector(InlineVector&& other) noexcept
    {
        for(T& t : other)
        {
            std::construct_at(AsPointer(m_Size++), std::move(t));
        }
    }

    constexpr InlineVector& operator=(InlineVector&& other) noexcept
    {
        if(this != &other)
        {
            clear();

            for(T& t : other)
            {
                std::construct_at(AsPointer(m_Size++), std::move(t));
            }
        }
        return *this;
    }

    void push_back(const T& value)
    {
        MLG_ABORTIF(m_Size >= N, "Exceeded InlineVector capacity");
        std::construct_at(AsPointer(m_Size++), value);
    }

    void push_back(T&& value)
    {
        MLG_ABORTIF(m_Size >= N, "Exceeded InlineVector capacity");
        std::construct_at(AsPointer(m_Size++), std::move(value));
    }

    template<typename... Args>
    reference emplace_back(Args&&... args)
    {
        MLG_ABORTIF(m_Size >= N, "Exceeded InlineVector capacity");
        T* ptr = AsPointer(m_Size++);
        std::construct_at(ptr, std::forward<Args>(args)...);
        return *ptr;
    }

    template<std::ranges::input_range R>
        requires std::convertible_to<std::ranges::range_reference_t<R>, value_type>
    constexpr void append_range(R&& range)
    {
        std::ranges::copy(std::forward<R>(range), std::back_inserter(*this));
    }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    constexpr iterator erase(const_iterator position) { return erase(position, position + 1); }

    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    constexpr iterator erase(const_iterator first, const_iterator last)
    {
        MLG_ABORTIF(first < cbegin() || last > cend(), "Range out of bounds");
        MLG_ABORTIF(first > last, "Invalid range");

        if(first == last)
        {
            return begin() + (first - cbegin());
        }

        const auto offset = first - cbegin();
        const auto count = last - first;

        iterator destination = begin() + offset;
        iterator newEnd = std::move(begin() + offset + count, end(), destination);

        std::destroy(newEnd, end());
        m_Size -= static_cast<size_t>(count);

        return begin() + offset;
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)

    reference operator[](const size_t index)
    {
        MLG_ABORTIF(index >= m_Size, "Index out of bounds");
        return *AsPointer(index);
    }

    const_reference operator[](const size_t index) const
    {
        MLG_ABORTIF(index >= m_Size, "Index out of bounds");
        return *AsPointer(index);
    }

    constexpr size_t capacity() const { return N; }
    constexpr size_t max_size() const { return N; }
    size_t size() const { return m_Size; }
    bool empty() const { return m_Size == 0; }
    bool full() const { return m_Size == N; }
    void clear()
    {
        for(T& t : *this)
        {
            std::destroy_at(&t);
        }
        m_Size = 0;
    }

    iterator begin() { return AsPointer(0); }
    iterator end() { return AsPointer(m_Size); }
    const_iterator begin() const { return AsPointer(0); }
    const_iterator end() const { return AsPointer(m_Size); }
    const_iterator cbegin() const { return AsPointer(0); }
    const_iterator cend() const { return AsPointer(m_Size); }
    reverse_iterator rbegin() { return reverse_iterator(end()); }
    const_reverse_iterator rbegin() const { return const_reverse_iterator(end()); }
    reverse_iterator rend() { return reverse_iterator(begin()); }
    const_reverse_iterator rend() const { return const_reverse_iterator(begin()); }

    pointer data() { return AsPointer(0); }
    const_pointer data() const { return AsPointer(0); }

    reference front()
    {
        MLG_ABORTIF(empty(), "InlineVector is empty");
        return *AsPointer(0);
    }

    const_reference front() const
    {
        MLG_ABORTIF(empty(), "InlineVector is empty");
        return *AsPointer(0);
    }

    reference back()
    {
        MLG_ABORTIF(empty(), "InlineVector is empty");
        return *AsPointer(m_Size - 1);
    }

    const_reference back() const
    {
        MLG_ABORTIF(empty(), "InlineVector is empty");
        return *AsPointer(m_Size - 1);
    }

    void pop_back()
    {
        MLG_ABORTIF(empty(), "InlineVector is empty");
        std::destroy_at(AsPointer(--m_Size));
    }

private:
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

    union
    {
        alignas(alignof(T)) std::byte m_Storage[sizeof(T) * N];
        T m_DebugElements[N];   // Only for viewing in the debugger.
    };

    size_t m_Size{};
};