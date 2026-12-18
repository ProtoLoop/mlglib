#include "InlineString.h"

#include <format>
#include <functional>
#include <gtest/gtest.h>
#include <string>
#include <string_view>
#include <utility>

// NOLINTBEGIN(readability-magic-numbers)

namespace
{
template<size_t N>
void
ExpectInlineString(const InlineString<N>& value, const std::string_view expected)
{
    ASSERT_EQ(value.size(), expected.size());
    EXPECT_EQ(value.empty(), expected.empty());
    EXPECT_EQ(std::string_view(value), expected);
    EXPECT_EQ(std::string_view(value.data(), value.size()), expected);
    EXPECT_EQ(value.data(), value.c_str());
    EXPECT_EQ(std::string_view(value.c_str(), value.size() + 1).back(), '\0');
    EXPECT_EQ(value.GetHashCode(), InlineString<N>::Hash(expected));
    EXPECT_EQ(std::hash<InlineString<N>>{}(value), value.GetHashCode());
}
} // namespace

TEST(InlineString, DefaultConstructionIsEmpty)
{
    const InlineString<8> value;
    ExpectInlineString(value, "");
}

TEST(InlineString, DefaultCapacityHolds255Characters)
{
    EXPECT_EQ(InlineString<>::kMaxLength, 255U);
    const std::string expected(255, 'a');
    const InlineString<> value(expected);
    ExpectInlineString(value, expected);
}

TEST(InlineString, ConstructsAtExactCapacity)
{
    const InlineString<5> value("hello");
    ExpectInlineString(value, "hello");
}

TEST(InlineString, TruncatesNonTerminatedArrayAtCapacity)
{
    const char source[] = { 'a', 'b', 'c', 'd' };
    const InlineString<3> value(source);
    ExpectInlineString(value, "abc");
}

TEST(InlineString, AssignsAtExactCapacity)
{
    InlineString<5> value("a");
    auto& result = (value = std::string_view("hello"));
    EXPECT_EQ(&result, &value);
    ExpectInlineString(value, "hello");
}

TEST(InlineString, AssignsShorterAndEmptyStrings)
{
    InlineString<5> value("hello");
    value = "hi";
    ExpectInlineString(value, "hi");
    EXPECT_EQ(value, InlineString<5>("hi"));

    value = "";
    ExpectInlineString(value, "");
    EXPECT_EQ(value, InlineString<5>());
}

TEST(InlineString, CopiesNonTerminatedView)
{
    char source[] = { 'a', 'b', 'c' };
    const InlineString<3> constructed(std::string_view(&source[0], sizeof(source)));
    InlineString<3> assigned;
    assigned = std::string_view(&source[0], sizeof(source));
    source[0] = 'z';

    ExpectInlineString(constructed, "abc");
    ExpectInlineString(assigned, "abc");
}

TEST(InlineString, PreservesEmbeddedNullCharacters)
{
    constexpr char source[] = { 'a', '\0', 'b' };
    const std::string_view expected(&source[0], sizeof(source));
    const InlineString<3> constructed(expected);
    InlineString<3> assigned;
    assigned = expected;

    ExpectInlineString(constructed, expected);
    ExpectInlineString(assigned, expected);
    EXPECT_EQ(constructed, assigned);
    EXPECT_NE(constructed, InlineString<3>("a"));
}

TEST(InlineString, CopyConstructionOwnsItsContents)
{
    InlineString<5> source("hello");
    const InlineString<5> copy(source);
    source = "bye";

    ExpectInlineString(copy, "hello");
    ExpectInlineString(source, "bye");
}

TEST(InlineString, CopyAssignmentReplacesContentsAndHash)
{
    InlineString<5> source("hi");
    InlineString<5> destination("hello");
    destination = source;
    source = "bye";

    ExpectInlineString(destination, "hi");
    ExpectInlineString(source, "bye");
}

TEST(InlineString, MoveConstructionPreservesContentsAndHash)
{
    InlineString<5> source("hello");
    // Exercise the rvalue operation even though InlineString is trivially copyable.
    // NOLINTNEXTLINE(performance-move-const-arg)
    const InlineString<5> destination(std::move(source));
    ExpectInlineString(destination, "hello");
}

TEST(InlineString, MoveAssignmentReplacesContentsAndHash)
{
    InlineString<5> source("hi");
    InlineString<5> destination("hello");
    // NOLINTNEXTLINE(performance-move-const-arg)
    destination = std::move(source);
    ExpectInlineString(destination, "hi");
}

TEST(InlineString, ConstructsFromSmallerCapacity)
{
    InlineString<3> source("abc");
    const InlineString<8> destination(source);
    source = "z";

    ExpectInlineString(destination, "abc");
    ExpectInlineString(source, "z");
}

TEST(InlineString, ComparesContentsLexicographically)
{
    const InlineString<5> first("alpha");
    const InlineString<5> equal("alpha");
    const InlineString<5> later("beta");
    const InlineString<5> prefix("alp");

    EXPECT_EQ(first, equal);
    EXPECT_FALSE(first != equal);
    EXPECT_NE(first, later);
    EXPECT_LT(first, later);
    EXPECT_GT(later, first);
    EXPECT_LT(prefix, first);
    EXPECT_LE(first, equal);
    EXPECT_GE(first, equal);
    EXPECT_EQ(first.GetHashCode(), equal.GetHashCode());
}

TEST(InlineString, FormatsBelowCapacity)
{
    const auto value = InlineString<16>::Format("{}:{}", "item", 7);
    ExpectInlineString(value, "item:7");
}

TEST(InlineString, FormatsEmptyString)
{
    const auto value = InlineString<5>::Format("{}", "");
    ExpectInlineString(value, "");
}

TEST(InlineString, FormatsAtExactCapacityWithoutEllipsis)
{
    const auto value = InlineString<5>::Format("{}", "hello");
    ExpectInlineString(value, "hello");
}

TEST(InlineString, FormattingOverflowAppendsEllipsis)
{
    const auto value = InlineString<5>::Format("{}", "abcdef");
    ExpectInlineString(value, "ab...");
    EXPECT_EQ(value, InlineString<5>("ab..."));
}

TEST(InlineString, ZeroCapacityStoresEmptyString)
{
    InlineString<0> value;
    ExpectInlineString(value, "");
    value = "";
    ExpectInlineString(value, "");
    ExpectInlineString(InlineString<0>(""), "");
    ExpectInlineString(InlineString<0>::Format("{}", "abc"), "");
}

TEST(InlineString, FormattingWithSmallCapacities)
{
    ExpectInlineString(InlineString<1>::Format("{}", "a"), "a");
    ExpectInlineString(InlineString<2>::Format("{}", "ab"), "ab");
    ExpectInlineString(InlineString<3>::Format("{}", "abc"), "abc");

    ExpectInlineString(InlineString<1>::Format("{}", "abcd"), "a");
    ExpectInlineString(InlineString<2>::Format("{}", "abcd"), "ab");
    ExpectInlineString(InlineString<3>::Format("{}", "abcd"), "...");
}

TEST(InlineString, SupportsFmtFormatting)
{
    const InlineString<5> value("hello");
    EXPECT_EQ(fmt::format("[{}]", value), "[hello]");
    EXPECT_EQ(fmt::format("{:>7}", value), "  hello");
}

TEST(InlineString, SupportsStdFormatting)
{
    const InlineString<5> value("hello");
    EXPECT_EQ(std::format("[{}]", value), "[hello]");
    EXPECT_EQ(std::format("{:>7}", value), "  hello");
}

// NOLINTEND(readability-magic-numbers)
