#pragma once

#include "Log.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <span>
#include <spdlog/fmt/fmt.h>
#include <string_view>

struct InlineStringHelper
{
    /// The default length for InlineString if no template argument is provided.
    static constexpr size_t kDefaultLength = 255;
};

/// A fixed-size string class that stores a string of up to N characters and a null terminator.
/// Storage for the string is in-place within the object itself.
/// The null terminator will add one extra character to the storage requirement.
/// So InlineString<255> requires 256 characters of storage.
template<size_t N = InlineStringHelper::kDefaultLength>
class InlineString
{
    template<size_t M>
    friend class InlineString;

    /// The size of the storage buffer, including the null terminator.
    static constexpr size_t kStorageSize = N + 1;

    static_assert(kStorageSize > 0, "Size must be greater than 0");

public:
    /// The maximum number of characters that can be stored, excluding the null terminator.
    static constexpr size_t kMaxLength = N;

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
    constexpr InlineString()
    {
        m_Chars[0] = '\0';
        m_Hash = Hash(*this); // NOLINT(cppcoreguidelines-prefer-member-initializer)
    }

    template<size_t M>
        requires(M <= N)
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
    constexpr explicit InlineString(InlineString<M> value)
        : m_Length(value.size())
    {
        for(size_t i = 0; i < m_Length; ++i)
        {
            m_Chars[i] = value.m_Chars[i];
        }
        m_Chars[m_Length] = '\0';

        m_Hash = Hash(*this);
    }

    template<size_t M>
        requires(M <= N + 1)
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
    constexpr explicit InlineString(const char (&value)[M])
        : m_Chars{}
    {
        constexpr size_t limit = (M < N) ? M : N;
        for(size_t i = 0; i < limit && '\0' != value[i]; ++i)
        {
            m_Chars[i] = value[i];
            ++m_Length;
        }
        m_Chars[m_Length] = '\0';

        m_Hash = Hash(*this);
    }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
    constexpr explicit InlineString(const std::string_view str)
        : m_Length((str.size() <= kMaxLength) ? str.size() : kMaxLength)
    {
        MLG_ASSERT(str.size() <= kMaxLength);

        for(size_t i = 0; i < m_Length; ++i)
        {
            m_Chars[i] = str[i];
        }
        m_Chars[m_Length] = '\0';

        m_Hash = Hash(*this);
    }

    InlineString& operator=(const std::string_view str)
    {
        MLG_ASSERT(str.size() <= kMaxLength);

        m_Length = (str.size() <= kMaxLength) ? str.size() : kMaxLength;

        for(size_t i = 0; i < m_Length; ++i)
        {
            m_Chars[i] = str[i];
        }
        m_Chars[m_Length] = '\0';

        m_Hash = Hash(*this);

        return *this;
    }

    constexpr size_t size() const { return m_Length; }

    constexpr bool empty() const { return m_Length == 0; }

    constexpr const char* c_str() const { return &m_Chars[0]; }

    constexpr const char* data() const { return &m_Chars[0]; }

    constexpr void clear()
    {
        m_Length = 0;
        m_Chars[0] = '\0';
        m_Hash = Hash(*this);
    }

    constexpr size_t GetHashCode() const { return m_Hash; }

    constexpr InlineString& Append(const std::string_view s)
    {
        const size_t appendLength =
            (m_Length + s.size() <= kMaxLength) ? s.size() : (kMaxLength - m_Length);
        for(size_t i = 0; i < appendLength; ++i)
        {
            m_Chars[m_Length + i] = s[i];
        }
        m_Length += appendLength;
        m_Chars[m_Length] = '\0';

        m_Hash = Hash(*this);

        return *this;
    }

    /// Formats a message into an InlineString.
    /// If the formatted message exceeds the buffer size, it will be truncated and an
    /// ellipsis will be appended.
    template<typename... Args>
    static InlineString Format(fmt::format_string<Args...> fmtStr, Args&&... args)
    {
        InlineString fs;
        auto result =
            fmt::format_to_n(&fs.m_Chars[0], kMaxLength, fmtStr, std::forward<Args>(args)...);

        if(result.size > kMaxLength && kMaxLength >= 3)
        {
            fs.m_Chars[kMaxLength - 3] = '.';
            fs.m_Chars[kMaxLength - 2] = '.';
            fs.m_Chars[kMaxLength - 1] = '.';
        }

        const size_t formattedSize = std::min(result.size, kMaxLength);
        fs.m_Length = formattedSize;
        fs.m_Chars[formattedSize] = '\0';
        fs.m_Hash = Hash(fs);

        return fs;
    }

    // NOLINTNEXTLINE(google-explicit-constructor)
    constexpr operator std::string_view() const { return std::string_view(&m_Chars[0], m_Length); }

    // NOLINTNEXTLINE(google-explicit-constructor)
    constexpr operator std::span<const char>() const noexcept
    {
        return std::span<const char>(&m_Chars[0], m_Length);
    }

    friend auto operator<=>(const InlineString& a, const InlineString& b)
    {
        return std::string_view(a) <=> std::string_view(b);
    }

    template<size_t M>
    friend auto operator<=>(const InlineString& a, const InlineString<M>& b)
    {
        return std::string_view(a) <=> std::string_view(b);
    }

    friend auto operator<=>(const InlineString& a, const std::string_view b)
    {
        return std::string_view(a) <=> b;
    }

    friend auto operator<=>(const std::string_view a, const InlineString& b)
    {
        return a <=> std::string_view(b);
    }

    friend bool operator==(const InlineString& a, const InlineString& b)
    {
        if(a.GetHashCode() == b.GetHashCode())
        {
            return std::string_view(a) == std::string_view(b);
        }

        return false;
    }

    template<size_t M>
    friend bool operator==(const InlineString& a, const InlineString<M>& b)
    {
        if(a.GetHashCode() == b.GetHashCode())
        {
            return std::string_view(a) == std::string_view(b);
        }

        return false;
    }

    friend bool operator==(const InlineString& a, const std::string_view b)
    {
        return std::string_view(a) == b;
    }

    friend bool operator==(const std::string_view a, const InlineString& b)
    {
        return a == std::string_view(b);
    }

    template<size_t M>
    friend bool operator!=(const InlineString& a, const InlineString<M>& b)
    {
        return !(a == b);
    }
    friend bool operator!=(const InlineString& a, const InlineString& b) { return !(a == b); }
    friend bool operator!=(const InlineString& a, const std::string_view b) { return !(a == b); }
    friend bool operator!=(const std::string_view a, const InlineString& b) { return !(a == b); }

    static constexpr size_t Hash(const std::string_view str) noexcept
    {
        constexpr uint64_t kOffsetBasis = 0xCBF29CE484222325;
        constexpr uint64_t kPrime = 0x100000001B3;

        uint64_t hash = kOffsetBasis;
        for(const char ch : str)
        {
            hash ^= static_cast<unsigned char>(ch);
            hash *= kPrime;
        }
        return static_cast<size_t>(hash);
    }

private:
    char m_Chars[kStorageSize];
    size_t m_Length{ 0 };
    size_t m_Hash{ 0 };
};

/// format_as is used by fmt::format for InlineString.
template<size_t N>
inline std::string_view
format_as(const InlineString<N>& str) noexcept
{
    return std::string_view(str);
}

/// Formatter specialization for InlineString to be used with std::format.
template<size_t N>
struct std::formatter<InlineString<N>> : std::formatter<std::string_view>
{
    auto format(const InlineString<N>& str, auto& context) const
    {
        return std::formatter<std::string_view>::format(std::string_view(str), context);
    }
};

/// Hash specialization for InlineString to be used in unordered containers.
template<size_t N>
struct std::hash<InlineString<N>>
{
    size_t operator()(const InlineString<N>& str) const noexcept { return str.GetHashCode(); }
};