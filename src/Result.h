#pragma once

#include "Log.h"

#include <expected>
#include <functional>

template<typename T = void>
class [[nodiscard]] Result;

template<>
class [[nodiscard]] Result<void>
{
public:
    struct OkType
    {
    };

    struct ErrorType
    {
    };
    static constexpr OkType Ok{};
    static constexpr ErrorType Error{};

    Result() = default;

    // NOLINTNEXTLINE(google-explicit-constructor)
    Result(ErrorType) {}

    // NOLINTNEXTLINE(google-explicit-constructor)
    Result(OkType)
        : m_Value(true)
    {
    }

    // NOLINTNEXTLINE(google-explicit-constructor)
    operator bool() const { return m_Value; }

private:
    bool m_Value{ false };
};

template<typename T>
class [[nodiscard]] Result<T&>
{
    using Storage = std::expected<std::reference_wrapper<T>, Result<>::ErrorType>;

    static constexpr std::unexpected<Result<>::ErrorType> Error{ Result<>::Error };

public:
    using value_type = T;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;

    Result() = default;

    /// Borrows an existing object without extending its lifetime.
    /// Deducing U through U& rejects rvalues, even when T is const.
    /// Requiring U* to convert to T* rejects conversions that create temporaries.
    template<typename U>
    // Exclude Result itself from being used as U
        requires(!std::is_same_v<std::remove_cvref_t<U>, Result>)
    // NOLINTNEXTLINE(google-explicit-constructor)
    Result(U& value)
        : m_Value(std::ref(value))
    {
        static_assert(std::convertible_to<U*, T*>,
            "Result<T&> requires a compatible lvalue without temporary conversion");
    }

    // NOLINTNEXTLINE(google-explicit-constructor)
    Result(Result<>::ErrorType)
        : m_Value(Error)
    {
    }

    explicit operator bool() const { return m_Value.has_value(); }
    reference Value() { return m_Value.value(); }
    const_reference Value() const { return m_Value.value(); }

    pointer operator->() { return &m_Value.value().get(); }
    const_pointer operator->() const { return &m_Value.value().get(); }

    reference operator*() { return m_Value.value().get(); }
    const_reference operator*() const { return m_Value.value().get(); }

    void Reset() { m_Value = Error; }

private:
    Storage m_Value{ Error };
};

template<typename T>
class [[nodiscard]] Result
{
    using Storage = std::expected<T, Result<>::ErrorType>;

    static constexpr std::unexpected<Result<>::ErrorType> Error{ Result<>::Error };

public:
    using value_type = T;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;

    Result() = default;

    // NOLINTNEXTLINE(google-explicit-constructor)
    Result(const T& value)
        requires std::is_copy_constructible_v<T>
        : m_Value(std::in_place, value)
    {
    }

    // NOLINTNEXTLINE(google-explicit-constructor)
    Result(T&& value)
        : m_Value(std::in_place, std::move(value))
    {
    }

    // NOLINTNEXTLINE(google-explicit-constructor)
    Result(Result<>::ErrorType)
        : m_Value(Error)
    {
    }

    explicit operator bool() const { return m_Value.has_value(); }
    reference Value() { return m_Value.value(); }
    const_reference Value() const { return m_Value.value(); }

    pointer operator->() { return &m_Value.value(); }
    const_pointer operator->() const { return &m_Value.value(); }

    reference operator*() { return m_Value.value(); }
    const_reference operator*() const { return m_Value.value(); }

    void Reset() { m_Value = Error; }

private:
    Storage m_Value{ Error };
};

#define MLG_CHECK(expr, ...)                                                                       \
    while(!MLG_VERIFY(expr __VA_OPT__(, ) __VA_ARGS__))                                            \
    {                                                                                              \
        return Result<>::Error;                                                                    \
    }

template<typename T>
inline Result<T>&&
MlgCheckResult(Result<T>&& result)
{
    MLG_ASSERT(result);
    return std::move(result);
}

template<typename T, typename... Args>
inline Result<T>&&
MlgCheckResult(Result<T>&& result,
    [[maybe_unused]] fmt::format_string<Args...> format,
    [[maybe_unused]] Args&&... args)
{
    MLG_ASSERT(result, format, std::forward<Args>(args)...);
    return std::move(result);
}

#define MLG_TRY_CAT_1(a, b) a##b
#define MLG_TRY_CAT(a, b) MLG_TRY_CAT_1(a, b)

/// The expression being assigned might be a template that contains commas.
/// e.g. MLG_TRY_ASSIGN(result, SomeTemplateFunction<int, float>(arg1, arg2));
/// Those commas will be incorrectly parsed by the preprocessor as separate macro arguments if
/// passed as, e.g. (decl, expr, ...). For this reason we use the variadic macro __VA_ARGS__ to
/// capture the entire expression, including any commas within template arguments, and pass the
/// whole thing to a proper function so the compiler parses the commas instead of the
/// preprocessor.
#define MLG_TRY_ASSIGN(decl, ...)                                                                  \
    auto MLG_TRY_CAT(name, __LINE__) = MlgCheckResult(__VA_ARGS__);                                \
    if(!MLG_TRY_CAT(name, __LINE__))                                                               \
    {                                                                                              \
        return Result<>::Error;                                                                    \
    }                                                                                              \
    decl = std::move(*MLG_TRY_CAT(name, __LINE__));