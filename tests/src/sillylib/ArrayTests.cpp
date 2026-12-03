#include "pch.h"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <limits>
#include <memory>
#include <numeric>
#include <ranges>
#include <span>
#include <tuple>

#include <sillylib/Array.h>

namespace {
	struct CopyMoveCounts {
		int copyConstructions = 0;
		int moveConstructions = 0;
		int copyAssignments = 0;
		int moveAssignments = 0;
		int destructions = 0;
	};

	CopyMoveCounts s_counts;

	class Counted {
	public:
		Counted() = default;

		explicit Counted(int value) :
			m_value(value)
		{
		}

		Counted(const Counted& other) :
			m_value(other.m_value)
		{
			++s_counts.copyConstructions;
		}

		Counted(Counted&& other) noexcept :
			m_value(other.m_value)
		{
			++s_counts.moveConstructions;
		}

		Counted& operator=(const Counted& other)
		{
			m_value = other.m_value;
			++s_counts.copyAssignments;
			return *this;
		}

		Counted& operator=(Counted&& other) noexcept
		{
			m_value = other.m_value;
			++s_counts.moveAssignments;
			return *this;
		}

		~Counted() { ++s_counts.destructions; }

		int Value() const { return m_value; }

	private:
		int m_value = 0;
	};

	class NoDefault {
	public:
		explicit NoDefault(int value) :
			m_value(value)
		{
		}

		int Value() const { return m_value; }

	private:
		int m_value;
	};

	int s_adlSwaps = 0;

	class AdlSwappable {
	public:
		explicit AdlSwappable(int value) :
			m_value(value)
		{
		}

		int Value() const { return m_value; }

		friend void swap(AdlSwappable& left, AdlSwappable& right) noexcept
		{
			++s_adlSwaps;
			std::swap(left.m_value, right.m_value);
		}

	private:
		int m_value;
	};

	class ThrowingSwap {
	public:
		explicit ThrowingSwap(int value) :
			m_value(value)
		{
		}

		int Value() const { return m_value; }

		friend void swap(ThrowingSwap& left, ThrowingSwap& right) { std::swap(left.m_value, right.m_value); }

	private:
		int m_value;
	};

	class NotSwappable {
	public:
		NotSwappable(const NotSwappable&) = delete;
		NotSwappable& operator=(const NotSwappable&) = delete;
	};

	int s_copyAssignmentsBeforeThrow = 0;

	class ThrowingCopyAssign {
	public:
		ThrowingCopyAssign() = default;

		explicit ThrowingCopyAssign(int value) :
			m_value(value)
		{
		}

		ThrowingCopyAssign(const ThrowingCopyAssign&) = default;

		ThrowingCopyAssign& operator=(const ThrowingCopyAssign& other)
		{
			if (s_copyAssignmentsBeforeThrow == 0)
			{
				throw std::runtime_error("copy assignment failed");
			}
			--s_copyAssignmentsBeforeThrow;
			m_value = other.m_value;
			return *this;
		}

	private:
		int m_value = 0;
	};

	class LessAndEqualOnly {
	public:
		explicit LessAndEqualOnly(int value) :
			m_value(value)
		{
		}

		friend bool operator==(const LessAndEqualOnly& left, const LessAndEqualOnly& right)
		{
			return left.m_value == right.m_value;
		}

		friend bool operator<(const LessAndEqualOnly& left, const LessAndEqualOnly& right)
		{
			return left.m_value < right.m_value;
		}

	private:
		int m_value;
	};

	class EqualityOnly {
	public:
		explicit EqualityOnly(int value) :
			m_value(value)
		{
		}

		friend bool operator==(const EqualityOnly&, const EqualityOnly&) = default;

	private:
		int m_value;
	};

	template<typename T>
	concept HasLessThan = requires(const T& left, const T& right) { left < right; };

	silly::Array<int, 3> ToSillyArray(const std::array<int, 3>& values)
	{
		return { values[0], values[1], values[2] };
	}
}

TEST(Array, IsAnAggregate)
{
	static_assert(std::is_aggregate_v<silly::Array<int, 3>>);
	static_assert(std::is_aggregate_v<silly::Array<std::string, 2>>);
}

TEST(Array, BraceInitializesElements)
{
	silly::Array<int, 3> braced{ 1, 2, 3 };
	silly::Array<int, 3> copyListInitialized = { 4, 5, 6 };
	silly::Array<int, 3> doubleBraced{ { 7, 8, 9 } };

	EXPECT_EQ(braced[0], 1);
	EXPECT_EQ(braced[1], 2);
	EXPECT_EQ(braced[2], 3);
	EXPECT_EQ(copyListInitialized[0], 4);
	EXPECT_EQ(copyListInitialized[1], 5);
	EXPECT_EQ(copyListInitialized[2], 6);
	EXPECT_EQ(doubleBraced[0], 7);
	EXPECT_EQ(doubleBraced[1], 8);
	EXPECT_EQ(doubleBraced[2], 9);
}

TEST(Array, EmptyBracesValueInitialize)
{
	silly::Array<int, 3> numbers{};
	EXPECT_EQ(numbers[0], 0);
	EXPECT_EQ(numbers[1], 0);
	EXPECT_EQ(numbers[2], 0);

	silly::Array<std::string, 2> words{};
	EXPECT_TRUE(words[0].empty());
	EXPECT_TRUE(words[1].empty());
}

TEST(Array, MissingInitializersAreValueInitialized)
{
	silly::Array<int, 4> numbers{ 7 };
	EXPECT_EQ(numbers[0], 7);
	EXPECT_EQ(numbers[1], 0);
	EXPECT_EQ(numbers[2], 0);
	EXPECT_EQ(numbers[3], 0);

	silly::Array<std::string, 3> words{ "first" };
	EXPECT_EQ(words[0], "first");
	EXPECT_TRUE(words[1].empty());
	EXPECT_TRUE(words[2].empty());
}

TEST(Array, HoldsClassTypes)
{
	silly::Array<std::string, 2> words{ "hello", "world" };
	EXPECT_EQ(words[0], "hello");
	EXPECT_EQ(words[1], "world");

	words[0] += "!";
	EXPECT_EQ(words[0], "hello!");
}

TEST(Array, HoldsTypesWithoutADefaultConstructor)
{
	static_assert(!std::is_default_constructible_v<NoDefault>);

	silly::Array<NoDefault, 2> values{ NoDefault(1), NoDefault(2) };
	EXPECT_EQ(values[0].Value(), 1);
	EXPECT_EQ(values[1].Value(), 2);
}

TEST(Array, StoresElementsInline)
{
	static_assert(sizeof(silly::Array<int, 3>) == 3 * sizeof(int));
	static_assert(sizeof(silly::Array<char, 5>) == 5);
	static_assert(alignof(silly::Array<double, 2>) == alignof(double));
	static_assert(std::is_standard_layout_v<silly::Array<int, 3>>);

	silly::Array<int, 3> numbers{ 1, 2, 3 };
	EXPECT_EQ(static_cast<const void*>(numbers.data()), static_cast<const void*>(&numbers));
}

TEST(Array, TrivialityFollowsTheElementType)
{
	static_assert(std::is_trivially_default_constructible_v<silly::Array<int, 3>>);
	static_assert(std::is_trivially_copyable_v<silly::Array<int, 3>>);
	static_assert(std::is_trivially_destructible_v<silly::Array<int, 3>>);

	static_assert(!std::is_trivially_copyable_v<silly::Array<std::string, 3>>);
	static_assert(!std::is_trivially_destructible_v<silly::Array<std::string, 3>>);
}

TEST(Array, MemberTypes)
{
	using Ints = silly::Array<int, 3>;
	static_assert(std::is_same_v<Ints::value_type, int>);
	static_assert(std::is_same_v<Ints::size_type, std::size_t>);
	static_assert(std::is_same_v<Ints::difference_type, std::ptrdiff_t>);
	static_assert(std::is_same_v<Ints::reference, int&>);
	static_assert(std::is_same_v<Ints::const_reference, const int&>);
	static_assert(std::is_same_v<Ints::pointer, int*>);
	static_assert(std::is_same_v<Ints::const_pointer, const int*>);
}

TEST(Array, SizeIsTheTemplateArgument)
{
	silly::Array<int, 3> three{};
	EXPECT_EQ(three.size(), 3u);
	EXPECT_EQ(three.max_size(), 3u);
	EXPECT_FALSE(three.empty());

	silly::Array<std::string, 1> one{};
	EXPECT_EQ(one.size(), 1u);
	EXPECT_EQ(one.max_size(), 1u);
	EXPECT_FALSE(one.empty());

	static_assert(std::is_same_v<decltype(three.size()), std::size_t>);
	static_assert(std::is_same_v<decltype(three.max_size()), std::size_t>);
}

TEST(Array, SubscriptReadsAndWritesElements)
{
	silly::Array<int, 3> numbers{ 1, 2, 3 };
	EXPECT_EQ(numbers[0], 1);
	EXPECT_EQ(numbers[1], 2);
	EXPECT_EQ(numbers[2], 3);

	numbers[1] = 20;
	EXPECT_EQ(numbers[1], 20);

	static_assert(std::is_same_v<decltype(numbers[0]), int&>);
}

TEST(Array, AtReadsAndWritesElements)
{
	silly::Array<int, 3> numbers{ 1, 2, 3 };
	EXPECT_EQ(numbers.at(0), 1);
	EXPECT_EQ(numbers.at(2), 3);

	numbers.at(1) = 20;
	EXPECT_EQ(numbers[1], 20);

	static_assert(std::is_same_v<decltype(numbers.at(0)), int&>);
}

TEST(Array, AtThrowsOutOfRangeForABadIndex)
{
	silly::Array<int, 3> numbers{ 1, 2, 3 };
	const silly::Array<int, 3>& constNumbers = numbers;

	EXPECT_THROW(static_cast<void>(numbers.at(3)), std::out_of_range);
	EXPECT_THROW(static_cast<void>(constNumbers.at(3)), std::out_of_range);
	EXPECT_THROW(static_cast<void>(numbers.at(std::numeric_limits<std::size_t>::max())), std::out_of_range);
	EXPECT_NO_THROW(static_cast<void>(numbers.at(2)));
}

TEST(Array, FrontAndBackAreTheEnds)
{
	silly::Array<int, 3> numbers{ 1, 2, 3 };
	EXPECT_EQ(numbers.front(), 1);
	EXPECT_EQ(numbers.back(), 3);
	EXPECT_EQ(&numbers.front(), &numbers[0]);
	EXPECT_EQ(&numbers.back(), &numbers[2]);

	numbers.front() = 10;
	numbers.back() = 30;
	EXPECT_EQ(numbers[0], 10);
	EXPECT_EQ(numbers[2], 30);

	silly::Array<int, 1> single{ 5 };
	EXPECT_EQ(&single.front(), &single.back());
}

TEST(Array, DataPointsAtTheFirstElement)
{
	silly::Array<int, 3> numbers{ 1, 2, 3 };
	EXPECT_EQ(numbers.data(), &numbers[0]);

	numbers.data()[2] = 30;
	EXPECT_EQ(numbers[2], 30);

	static_assert(std::is_same_v<decltype(numbers.data()), int*>);
}

TEST(Array, ConstArrayGivesConstAccess)
{
	const silly::Array<int, 3> numbers{ 1, 2, 3 };
	EXPECT_EQ(numbers[1], 2);
	EXPECT_EQ(numbers.at(1), 2);
	EXPECT_EQ(numbers.front(), 1);
	EXPECT_EQ(numbers.back(), 3);
	EXPECT_EQ(numbers.data()[2], 3);

	static_assert(std::is_same_v<decltype(numbers[0]), const int&>);
	static_assert(std::is_same_v<decltype(numbers.at(0)), const int&>);
	static_assert(std::is_same_v<decltype(numbers.front()), const int&>);
	static_assert(std::is_same_v<decltype(numbers.back()), const int&>);
	static_assert(std::is_same_v<decltype(numbers.data()), const int*>);
}

TEST(Array, CopyConstructionCopiesEveryElement)
{
	silly::Array<Counted, 3> source{ Counted(1), Counted(2), Counted(3) };
	s_counts = {};

	silly::Array<Counted, 3> copy(source);
	EXPECT_EQ(s_counts.copyConstructions, 3);
	EXPECT_EQ(s_counts.moveConstructions, 0);
	EXPECT_EQ(copy[0].Value(), 1);
	EXPECT_EQ(copy[1].Value(), 2);
	EXPECT_EQ(copy[2].Value(), 3);
	EXPECT_EQ(source[0].Value(), 1);
}

TEST(Array, MoveConstructionMovesEveryElement)
{
	silly::Array<Counted, 3> source{ Counted(1), Counted(2), Counted(3) };
	s_counts = {};

	silly::Array<Counted, 3> moved(std::move(source));
	EXPECT_EQ(s_counts.moveConstructions, 3);
	EXPECT_EQ(s_counts.copyConstructions, 0);
	EXPECT_EQ(moved[0].Value(), 1);
	EXPECT_EQ(moved[1].Value(), 2);
	EXPECT_EQ(moved[2].Value(), 3);
}

TEST(Array, AssignmentIsElementwise)
{
	silly::Array<Counted, 3> source{ Counted(1), Counted(2), Counted(3) };
	silly::Array<Counted, 3> target{ Counted(7), Counted(8), Counted(9) };
	s_counts = {};

	target = source;
	EXPECT_EQ(s_counts.copyAssignments, 3);
	EXPECT_EQ(s_counts.copyConstructions, 0);
	EXPECT_EQ(s_counts.destructions, 0);
	EXPECT_EQ(target[0].Value(), 1);
	EXPECT_EQ(target[1].Value(), 2);
	EXPECT_EQ(target[2].Value(), 3);

	silly::Array<Counted, 3> other{ Counted(4), Counted(5), Counted(6) };
	s_counts = {};

	target = std::move(other);
	EXPECT_EQ(s_counts.moveAssignments, 3);
	EXPECT_EQ(s_counts.moveConstructions, 0);
	EXPECT_EQ(s_counts.destructions, 0);
	EXPECT_EQ(target[0].Value(), 4);
	EXPECT_EQ(target[1].Value(), 5);
	EXPECT_EQ(target[2].Value(), 6);
}

TEST(Array, DestroysEveryElement)
{
	{
		silly::Array<Counted, 3> values{ Counted(1), Counted(2), Counted(3) };
		s_counts = {};
	}
	EXPECT_EQ(s_counts.destructions, 3);
}

TEST(Array, HoldsMoveOnlyElements)
{
	using Pointers = silly::Array<std::unique_ptr<int>, 2>;
	static_assert(!std::is_copy_constructible_v<Pointers>);
	static_assert(!std::is_copy_assignable_v<Pointers>);
	static_assert(std::is_nothrow_move_constructible_v<Pointers>);
	static_assert(std::is_nothrow_move_assignable_v<Pointers>);

	Pointers source{ std::make_unique<int>(1), std::make_unique<int>(2) };
	Pointers target(std::move(source));
	EXPECT_EQ(source[0].get(), nullptr);
	EXPECT_EQ(source[1].get(), nullptr);
	ASSERT_NE(target[0].get(), nullptr);
	ASSERT_NE(target[1].get(), nullptr);
	EXPECT_EQ(*target[0], 1);
	EXPECT_EQ(*target[1], 2);
}

TEST(Array, AccessIsNoexceptExceptAt)
{
	using Ints = silly::Array<int, 3>;
	static_assert(noexcept(std::declval<Ints&>()[0]));
	static_assert(noexcept(std::declval<const Ints&>()[0]));
	static_assert(noexcept(std::declval<Ints&>().front()));
	static_assert(noexcept(std::declval<const Ints&>().front()));
	static_assert(noexcept(std::declval<Ints&>().back()));
	static_assert(noexcept(std::declval<const Ints&>().back()));
	static_assert(noexcept(std::declval<Ints&>().data()));
	static_assert(noexcept(std::declval<const Ints&>().data()));
	static_assert(noexcept(std::declval<const Ints&>().size()));
	static_assert(noexcept(std::declval<const Ints&>().max_size()));
	static_assert(noexcept(std::declval<const Ints&>().empty()));

	static_assert(!noexcept(std::declval<Ints&>().at(0)));
	static_assert(!noexcept(std::declval<const Ints&>().at(0)));
}

TEST(Array, AccessWorksInConstantExpressions)
{
	static constexpr silly::Array<int, 3> numbers{ 1, 2, 3 };
	static_assert(numbers[0] == 1);
	static_assert(numbers.at(1) == 2);
	static_assert(numbers.front() == 1);
	static_assert(numbers.back() == 3);
	static_assert(numbers.data()[2] == 3);
	static_assert(numbers.size() == 3);
	static_assert(numbers.max_size() == 3);
	static_assert(!numbers.empty());

	constexpr int sum = [] {
		silly::Array<int, 3> local{};
		local[0] = 1;
		local.at(1) = 2;
		local.back() = 3;
		local.front() += 10;
		local.data()[1] += 20;
		return local[0] + local[1] + local[2];
	}();
	static_assert(sum == 36);
	EXPECT_EQ(sum, 36);
}

TEST(Array, IteratorTypesAreRawPointers)
{
	using Ints = silly::Array<int, 3>;
	static_assert(std::is_same_v<Ints::iterator, int*>);
	static_assert(std::is_same_v<Ints::const_iterator, const int*>);
	static_assert(std::is_same_v<decltype(std::declval<Ints&>().begin()), Ints::iterator>);
	static_assert(std::is_same_v<decltype(std::declval<Ints&>().end()), Ints::iterator>);
}

TEST(Array, ConstArrayGivesConstIterators)
{
	using Ints = silly::Array<int, 3>;
	static_assert(std::is_same_v<decltype(std::declval<const Ints&>().begin()), Ints::const_iterator>);
	static_assert(std::is_same_v<decltype(std::declval<const Ints&>().end()), Ints::const_iterator>);
	static_assert(std::is_same_v<decltype(std::declval<Ints&>().cbegin()), Ints::const_iterator>);
	static_assert(std::is_same_v<decltype(std::declval<Ints&>().cend()), Ints::const_iterator>);
	static_assert(std::is_same_v<decltype(std::declval<const Ints&>().cbegin()), Ints::const_iterator>);
	static_assert(std::is_same_v<decltype(std::declval<const Ints&>().cend()), Ints::const_iterator>);

	Ints numbers{ 1, 2, 3 };
	const Ints& constNumbers = numbers;
	EXPECT_EQ(constNumbers.begin(), numbers.begin());
	EXPECT_EQ(constNumbers.end(), numbers.end());
	EXPECT_EQ(numbers.cbegin(), numbers.begin());
	EXPECT_EQ(numbers.cend(), numbers.end());
}

TEST(Array, BeginAndEndSpanTheElements)
{
	silly::Array<int, 3> numbers{ 1, 2, 3 };
	EXPECT_EQ(numbers.begin(), numbers.data());
	EXPECT_EQ(numbers.end(), numbers.data() + numbers.size());
	EXPECT_EQ(numbers.end() - numbers.begin(), 3);
	EXPECT_EQ(*numbers.begin(), 1);
	EXPECT_EQ(*(numbers.end() - 1), 3);

	const silly::Array<int, 3>& constNumbers = numbers;
	EXPECT_EQ(constNumbers.begin(), constNumbers.data());
	EXPECT_EQ(constNumbers.end(), constNumbers.data() + constNumbers.size());

	silly::Array<int, 1> single{ 5 };
	EXPECT_EQ(single.begin() + 1, single.end());
}

TEST(Array, RangeForVisitsEveryElementInOrder)
{
	silly::Array<int, 4> numbers{ 1, 2, 3, 4 };
	std::vector<int> visited;
	for (int value : numbers)
	{
		visited.push_back(value);
	}
	EXPECT_EQ(visited, (std::vector<int>{ 1, 2, 3, 4 }));

	const silly::Array<int, 4>& constNumbers = numbers;
	std::vector<int> constVisited;
	for (const int& value : constNumbers)
	{
		constVisited.push_back(value);
	}
	EXPECT_EQ(constVisited, (std::vector<int>{ 1, 2, 3, 4 }));
}

TEST(Array, RangeForCanWriteThroughReferences)
{
	silly::Array<std::string, 3> words{ "a", "b", "c" };
	for (auto& word : words)
	{
		word += "!";
	}
	EXPECT_EQ(words[0], "a!");
	EXPECT_EQ(words[1], "b!");
	EXPECT_EQ(words[2], "c!");
}

TEST(Array, SortMatchesStdArray)
{
	silly::Array<int, 6> sillyNumbers{ 5, 3, 9, 1, 7, 3 };
	std::array<int, 6> stdNumbers{ 5, 3, 9, 1, 7, 3 };

	std::sort(sillyNumbers.begin(), sillyNumbers.end());
	std::sort(stdNumbers.begin(), stdNumbers.end());

	EXPECT_TRUE(std::equal(sillyNumbers.begin(), sillyNumbers.end(), stdNumbers.begin(), stdNumbers.end()));
}

TEST(Array, ReverseMatchesStdArray)
{
	silly::Array<int, 5> sillyNumbers{ 1, 2, 3, 4, 5 };
	std::array<int, 5> stdNumbers{ 1, 2, 3, 4, 5 };

	std::reverse(sillyNumbers.begin(), sillyNumbers.end());
	std::reverse(stdNumbers.begin(), stdNumbers.end());

	EXPECT_TRUE(std::equal(sillyNumbers.begin(), sillyNumbers.end(), stdNumbers.begin(), stdNumbers.end()));
}

TEST(Array, FindMatchesStdArray)
{
	silly::Array<int, 5> sillyNumbers{ 4, 8, 15, 16, 23 };
	std::array<int, 5> stdNumbers{ 4, 8, 15, 16, 23 };

	EXPECT_EQ(std::find(sillyNumbers.begin(), sillyNumbers.end(), 15) - sillyNumbers.begin(),
		std::find(stdNumbers.begin(), stdNumbers.end(), 15) - stdNumbers.begin());
	EXPECT_EQ(std::find(sillyNumbers.begin(), sillyNumbers.end(), 42), sillyNumbers.end());
}

TEST(Array, AccumulateMatchesStdArray)
{
	silly::Array<int, 5> sillyNumbers{ 4, 8, 15, 16, 23 };
	std::array<int, 5> stdNumbers{ 4, 8, 15, 16, 23 };

	EXPECT_EQ(std::accumulate(sillyNumbers.begin(), sillyNumbers.end(), 0),
		std::accumulate(stdNumbers.begin(), stdNumbers.end(), 0));
	EXPECT_EQ(std::accumulate(sillyNumbers.cbegin(), sillyNumbers.cend(), 0), 66);
}

TEST(Array, IsAContiguousSizedRange)
{
	static_assert(std::ranges::contiguous_range<silly::Array<int, 3>>);
	static_assert(std::ranges::sized_range<silly::Array<int, 3>>);
	static_assert(std::ranges::contiguous_range<const silly::Array<int, 3>>);
	static_assert(std::ranges::sized_range<const silly::Array<int, 3>>);

	silly::Array<int, 3> numbers{ 1, 2, 3 };
	EXPECT_EQ(std::ranges::size(numbers), 3u);
	EXPECT_EQ(std::ranges::data(numbers), numbers.data());
}

TEST(Array, SpanCanViewTheElements)
{
	silly::Array<int, 3> numbers{ 1, 2, 3 };
	std::span<int> view(numbers);
	EXPECT_EQ(view.data(), numbers.data());
	EXPECT_EQ(view.size(), 3u);

	view[1] = 20;
	EXPECT_EQ(numbers[1], 20);

	const silly::Array<int, 3>& constNumbers = numbers;
	std::span<const int> constView(constNumbers);
	EXPECT_EQ(constView.data(), numbers.data());
	EXPECT_EQ(constView[1], 20);
}

TEST(Array, IteratorsWorkInConstantExpressions)
{
	static constexpr silly::Array<int, 3> numbers{ 1, 2, 3 };
	static_assert(*numbers.begin() == 1);
	static_assert(*(numbers.end() - 1) == 3);
	static_assert(numbers.end() - numbers.begin() == 3);
	static_assert(numbers.cbegin() == numbers.begin());
	static_assert(numbers.cend() == numbers.end());

	constexpr int sum = [] {
		silly::Array<int, 4> local{ 1, 2, 3, 4 };
		for (int& value : local)
		{
			value *= 10;
		}
		int total = 0;
		for (int value : local)
		{
			total += value;
		}
		return total;
	}();
	static_assert(sum == 100);
	EXPECT_EQ(sum, 100);
}

TEST(Array, IteratorFunctionsAreNoexcept)
{
	using Ints = silly::Array<int, 3>;
	static_assert(noexcept(std::declval<Ints&>().begin()));
	static_assert(noexcept(std::declval<const Ints&>().begin()));
	static_assert(noexcept(std::declval<Ints&>().end()));
	static_assert(noexcept(std::declval<const Ints&>().end()));
	static_assert(noexcept(std::declval<Ints&>().cbegin()));
	static_assert(noexcept(std::declval<const Ints&>().cbegin()));
	static_assert(noexcept(std::declval<Ints&>().cend()));
	static_assert(noexcept(std::declval<const Ints&>().cend()));
}

TEST(Array, FillSetsEveryElement)
{
	silly::Array<int, 4> numbers{ 1, 2, 3, 4 };
	numbers.fill(7);
	EXPECT_EQ(numbers[0], 7);
	EXPECT_EQ(numbers[1], 7);
	EXPECT_EQ(numbers[2], 7);
	EXPECT_EQ(numbers[3], 7);

	silly::Array<std::string, 3> words{ "a", "b", "c" };
	const std::string filler = "same";
	words.fill(filler);
	EXPECT_EQ(words[0], "same");
	EXPECT_EQ(words[1], "same");
	EXPECT_EQ(words[2], "same");
	EXPECT_EQ(filler, "same");
}

TEST(Array, FillCopyAssignsEachElement)
{
	silly::Array<Counted, 3> values{ Counted(1), Counted(2), Counted(3) };
	const Counted filler(9);
	s_counts = {};

	values.fill(filler);
	EXPECT_EQ(s_counts.copyAssignments, 3);
	EXPECT_EQ(s_counts.copyConstructions, 0);
	EXPECT_EQ(s_counts.destructions, 0);
	EXPECT_EQ(values[0].Value(), 9);
	EXPECT_EQ(values[1].Value(), 9);
	EXPECT_EQ(values[2].Value(), 9);
}

TEST(Array, FillLetsCopyAssignmentExceptionsThrough)
{
	static_assert(!noexcept(std::declval<silly::Array<int, 3>&>().fill(0)));

	silly::Array<ThrowingCopyAssign, 3> values{};
	const ThrowingCopyAssign filler(9);
	s_copyAssignmentsBeforeThrow = 1;
	EXPECT_THROW(values.fill(filler), std::runtime_error);
}

TEST(Array, SwapExchangesElements)
{
	const silly::Array<int, 3> firstValues{ 1, 2, 3 };
	const silly::Array<int, 3> secondValues{ 4, 5, 6 };
	silly::Array<int, 3> first = firstValues;
	silly::Array<int, 3> second = secondValues;

	first.swap(second);
	EXPECT_EQ(first, secondValues);
	EXPECT_EQ(second, firstValues);

	swap(first, second);
	EXPECT_EQ(first, firstValues);
	EXPECT_EQ(second, secondValues);

	silly::Array<std::string, 2> words{ "a", "b" };
	silly::Array<std::string, 2> others{ "c", "d" };
	swap(words, others);
	EXPECT_EQ(words[0], "c");
	EXPECT_EQ(words[1], "d");
	EXPECT_EQ(others[0], "a");
	EXPECT_EQ(others[1], "b");
}

TEST(Array, SwapKeepsIteratorsPointingIntoTheSameArray)
{
	silly::Array<int, 3> first{ 1, 2, 3 };
	silly::Array<int, 3> second{ 4, 5, 6 };
	int* firstBegin = first.begin();
	int* secondBegin = second.begin();

	first.swap(second);

	EXPECT_EQ(first.begin(), firstBegin);
	EXPECT_EQ(second.begin(), secondBegin);
	EXPECT_EQ(*firstBegin, 4);
	EXPECT_EQ(*(firstBegin + 2), 6);
	EXPECT_EQ(*secondBegin, 1);
	EXPECT_EQ(*(secondBegin + 2), 3);
}

TEST(Array, SwapUsesTheElementsOwnSwap)
{
	silly::Array<AdlSwappable, 3> first{ AdlSwappable(1), AdlSwappable(2), AdlSwappable(3) };
	silly::Array<AdlSwappable, 3> second{ AdlSwappable(4), AdlSwappable(5), AdlSwappable(6) };
	s_adlSwaps = 0;

	first.swap(second);
	EXPECT_EQ(s_adlSwaps, 3);
	EXPECT_EQ(first[0].Value(), 4);
	EXPECT_EQ(first[2].Value(), 6);
	EXPECT_EQ(second[0].Value(), 1);
	EXPECT_EQ(second[2].Value(), 3);

	s_adlSwaps = 0;
	swap(first, second);
	EXPECT_EQ(s_adlSwaps, 3);
	EXPECT_EQ(first[0].Value(), 1);
	EXPECT_EQ(second[0].Value(), 4);
}

TEST(Array, SwapIsNoexceptExactlyWhenTheElementSwapIs)
{
	using Ints = silly::Array<int, 3>;
	using Adl = silly::Array<AdlSwappable, 2>;
	using Throwing = silly::Array<ThrowingSwap, 2>;

	static_assert(noexcept(std::declval<Ints&>().swap(std::declval<Ints&>())));
	static_assert(std::is_nothrow_swappable_v<Ints>);
	static_assert(noexcept(std::declval<Adl&>().swap(std::declval<Adl&>())));
	static_assert(std::is_nothrow_swappable_v<Adl>);

	static_assert(!noexcept(std::declval<Throwing&>().swap(std::declval<Throwing&>())));
	static_assert(std::is_swappable_v<Throwing>);
	static_assert(!std::is_nothrow_swappable_v<Throwing>);

	Throwing first{ ThrowingSwap(1), ThrowingSwap(2) };
	Throwing second{ ThrowingSwap(3), ThrowingSwap(4) };
	swap(first, second);
	EXPECT_EQ(first[0].Value(), 3);
	EXPECT_EQ(first[1].Value(), 4);
	EXPECT_EQ(second[0].Value(), 1);
	EXPECT_EQ(second[1].Value(), 2);
}

TEST(Array, NotSwappableWhenTheElementIsNotSwappable)
{
	static_assert(!std::is_swappable_v<NotSwappable>);
	static_assert(!std::is_swappable_v<silly::Array<NotSwappable, 2>>);
	static_assert(std::is_swappable_v<silly::Array<int, 2>>);
	static_assert(std::is_swappable_v<silly::Array<std::string, 2>>);
}

TEST(Array, EqualityComparesEveryElement)
{
	const silly::Array<int, 3> numbers{ 1, 2, 3 };
	const silly::Array<int, 3> same{ 1, 2, 3 };
	const silly::Array<int, 3> differentFirst{ 0, 2, 3 };
	const silly::Array<int, 3> differentMiddle{ 1, 0, 3 };
	const silly::Array<int, 3> differentLast{ 1, 2, 0 };

	EXPECT_TRUE(numbers == same);
	EXPECT_FALSE(numbers != same);
	EXPECT_FALSE(numbers == differentFirst);
	EXPECT_TRUE(numbers != differentFirst);
	EXPECT_FALSE(numbers == differentMiddle);
	EXPECT_TRUE(numbers != differentMiddle);
	EXPECT_FALSE(numbers == differentLast);
	EXPECT_TRUE(numbers != differentLast);

	static_assert(std::is_same_v<decltype(numbers == same), bool>);

	const silly::Array<std::string, 2> words{ "a", "b" };
	const silly::Array<std::string, 2> sameWords{ "a", "b" };
	const silly::Array<std::string, 2> otherWords{ "a", "c" };
	EXPECT_TRUE(words == sameWords);
	EXPECT_TRUE(words != otherWords);
}

TEST(Array, OrderingIsLexicographicLikeStdArray)
{
	const std::vector<std::array<int, 3>> samples{
		{ 1, 2, 3 },
		{ 1, 2, 4 },
		{ 1, 3, 0 },
		{ 0, 9, 9 },
		{ 2, 0, 0 },
		{ 1, 2, 3 },
	};

	for (const std::array<int, 3>& stdLeft : samples)
	{
		for (const std::array<int, 3>& stdRight : samples)
		{
			SCOPED_TRACE(testing::PrintToString(stdLeft) + " vs " + testing::PrintToString(stdRight));
			const silly::Array<int, 3> left = ToSillyArray(stdLeft);
			const silly::Array<int, 3> right = ToSillyArray(stdRight);

			EXPECT_EQ(left == right, stdLeft == stdRight);
			EXPECT_EQ(left != right, stdLeft != stdRight);
			EXPECT_EQ(left < right, stdLeft < stdRight);
			EXPECT_EQ(left <= right, stdLeft <= stdRight);
			EXPECT_EQ(left > right, stdLeft > stdRight);
			EXPECT_EQ(left >= right, stdLeft >= stdRight);
			EXPECT_TRUE((left <=> right) == (stdLeft <=> stdRight));
		}
	}
}

TEST(Array, ThreeWayResultFollowsTheElementType)
{
	static_assert(std::is_same_v<std::compare_three_way_result_t<silly::Array<int, 2>>, std::strong_ordering>);
	static_assert(std::is_same_v<std::compare_three_way_result_t<silly::Array<std::string, 2>>, std::strong_ordering>);
	static_assert(std::is_same_v<std::compare_three_way_result_t<silly::Array<double, 2>>, std::partial_ordering>);
	static_assert(std::is_same_v<std::compare_three_way_result_t<silly::Array<LessAndEqualOnly, 2>>, std::weak_ordering>);
}

TEST(Array, NaNComparesUnordered)
{
	const double nan = std::numeric_limits<double>::quiet_NaN();
	const silly::Array<double, 2> withNaN{ 1.0, nan };
	const silly::Array<double, 2> alsoWithNaN{ 1.0, nan };
	const silly::Array<double, 2> plain{ 1.0, 2.0 };

	EXPECT_TRUE((withNaN <=> plain) == std::partial_ordering::unordered);
	EXPECT_TRUE((plain <=> withNaN) == std::partial_ordering::unordered);
	EXPECT_FALSE(withNaN < plain);
	EXPECT_FALSE(withNaN <= plain);
	EXPECT_FALSE(withNaN > plain);
	EXPECT_FALSE(withNaN >= plain);
	EXPECT_FALSE(withNaN == alsoWithNaN);
	EXPECT_TRUE(withNaN != alsoWithNaN);

	const silly::Array<double, 2> nanFirst{ nan, 0.0 };
	const silly::Array<double, 2> ordered{ 0.0, 1.0 };
	const std::array<double, 2> stdNanFirst{ nan, 0.0 };
	const std::array<double, 2> stdOrdered{ 0.0, 1.0 };
	EXPECT_TRUE((nanFirst <=> ordered) == std::partial_ordering::unordered);
	EXPECT_TRUE((stdNanFirst <=> stdOrdered) == std::partial_ordering::unordered);
}

TEST(Array, LessThanAloneGivesWeakOrdering)
{
	static_assert(!std::three_way_comparable<LessAndEqualOnly>);

	const silly::Array<LessAndEqualOnly, 2> small{ LessAndEqualOnly(1), LessAndEqualOnly(2) };
	const silly::Array<LessAndEqualOnly, 2> large{ LessAndEqualOnly(1), LessAndEqualOnly(3) };
	const silly::Array<LessAndEqualOnly, 2> sameAsSmall{ LessAndEqualOnly(1), LessAndEqualOnly(2) };

	EXPECT_TRUE((small <=> large) == std::weak_ordering::less);
	EXPECT_TRUE((large <=> small) == std::weak_ordering::greater);
	EXPECT_TRUE((small <=> sameAsSmall) == std::weak_ordering::equivalent);
	EXPECT_TRUE(small < large);
	EXPECT_TRUE(large >= small);
	EXPECT_TRUE(small == sameAsSmall);
	EXPECT_TRUE(small != large);
}

TEST(Array, NoOrderingWithoutElementOrdering)
{
	static_assert(HasLessThan<silly::Array<int, 2>>);
	static_assert(!HasLessThan<EqualityOnly>);
	static_assert(!HasLessThan<silly::Array<EqualityOnly, 2>>);
	static_assert(!std::three_way_comparable<silly::Array<EqualityOnly, 2>>);
	static_assert(std::equality_comparable<silly::Array<EqualityOnly, 2>>);

	const silly::Array<EqualityOnly, 2> values{ EqualityOnly(1), EqualityOnly(2) };
	const silly::Array<EqualityOnly, 2> sameValues{ EqualityOnly(1), EqualityOnly(2) };
	const silly::Array<EqualityOnly, 2> otherValues{ EqualityOnly(1), EqualityOnly(3) };
	EXPECT_TRUE(values == sameValues);
	EXPECT_TRUE(values != otherValues);
}

TEST(Array, FillSwapAndComparisonsWorkInConstantExpressions)
{
	static constexpr silly::Array<int, 3> small{ 1, 2, 3 };
	static constexpr silly::Array<int, 3> large{ 1, 2, 4 };
	static constexpr silly::Array<int, 3> sameAsSmall{ 1, 2, 3 };
	static_assert(small == sameAsSmall);
	static_assert(small != large);
	static_assert(small < large);
	static_assert(small <= sameAsSmall);
	static_assert(large > small);
	static_assert(large >= small);
	static_assert((small <=> large) == std::strong_ordering::less);
	static_assert((small <=> sameAsSmall) == std::strong_ordering::equal);

	constexpr bool fillAndSwapWork = [] {
		silly::Array<int, 3> first{ 1, 2, 3 };
		silly::Array<int, 3> second{};
		second.fill(7);
		first.swap(second);
		const bool memberSwapped = first == silly::Array<int, 3>{ 7, 7, 7 } && second == silly::Array<int, 3>{ 1, 2, 3 };
		swap(first, second);
		const bool freeSwapped = first == silly::Array<int, 3>{ 1, 2, 3 } && second == silly::Array<int, 3>{ 7, 7, 7 };
		return memberSwapped && freeSwapped;
	}();
	static_assert(fillAndSwapWork);
	EXPECT_TRUE(fillAndSwapWork);
}

TEST(Array, ZeroSizeIsAnAggregate)
{
	static_assert(std::is_aggregate_v<silly::Array<int, 0>>);
	static_assert(std::is_aggregate_v<silly::Array<NoDefault, 0>>);
	static_assert(std::is_default_constructible_v<silly::Array<int, 0>>);
	static_assert(std::is_default_constructible_v<silly::Array<NoDefault, 0>>);

	[[maybe_unused]] silly::Array<int, 0> defaultInitialized;
	silly::Array<int, 0> valueInitialized{};
	silly::Array<NoDefault, 0> noDefault{};
	EXPECT_TRUE(valueInitialized.empty());
	EXPECT_TRUE(noDefault.empty());
}

TEST(Array, ZeroSizeMemberTypes)
{
	using Zero = silly::Array<int, 0>;
	static_assert(std::is_same_v<Zero::value_type, int>);
	static_assert(std::is_same_v<Zero::size_type, std::size_t>);
	static_assert(std::is_same_v<Zero::difference_type, std::ptrdiff_t>);
	static_assert(std::is_same_v<Zero::reference, int&>);
	static_assert(std::is_same_v<Zero::const_reference, const int&>);
	static_assert(std::is_same_v<Zero::pointer, int*>);
	static_assert(std::is_same_v<Zero::const_pointer, const int*>);
	static_assert(std::is_same_v<Zero::iterator, int*>);
	static_assert(std::is_same_v<Zero::const_iterator, const int*>);

	static_assert(std::is_same_v<decltype(std::declval<Zero&>()[0]), int&>);
	static_assert(std::is_same_v<decltype(std::declval<const Zero&>()[0]), const int&>);
	static_assert(std::is_same_v<decltype(std::declval<Zero&>().at(0)), int&>);
	static_assert(std::is_same_v<decltype(std::declval<const Zero&>().at(0)), const int&>);
	static_assert(std::is_same_v<decltype(std::declval<Zero&>().front()), int&>);
	static_assert(std::is_same_v<decltype(std::declval<const Zero&>().front()), const int&>);
	static_assert(std::is_same_v<decltype(std::declval<Zero&>().back()), int&>);
	static_assert(std::is_same_v<decltype(std::declval<const Zero&>().back()), const int&>);
	static_assert(std::is_same_v<decltype(std::declval<Zero&>().data()), int*>);
	static_assert(std::is_same_v<decltype(std::declval<const Zero&>().data()), const int*>);
	static_assert(std::is_same_v<decltype(std::declval<Zero&>().begin()), int*>);
	static_assert(std::is_same_v<decltype(std::declval<const Zero&>().begin()), const int*>);
	static_assert(std::is_same_v<decltype(std::declval<Zero&>().cbegin()), const int*>);
}

TEST(Array, ZeroSizeIsEmpty)
{
	silly::Array<int, 0> zero{};
	EXPECT_EQ(zero.size(), 0u);
	EXPECT_EQ(zero.max_size(), 0u);
	EXPECT_TRUE(zero.empty());
	static_cast<void>(zero.data());

	const silly::Array<int, 0>& constZero = zero;
	static_cast<void>(constZero.data());
}

TEST(Array, ZeroSizeBeginEqualsEnd)
{
	silly::Array<int, 0> zero{};
	const silly::Array<int, 0>& constZero = zero;
	EXPECT_EQ(zero.begin(), zero.end());
	EXPECT_EQ(constZero.begin(), constZero.end());
	EXPECT_EQ(zero.cbegin(), zero.cend());

	int visits = 0;
	for (const int& value : zero)
	{
		static_cast<void>(value);
		++visits;
	}
	EXPECT_EQ(visits, 0);

	static_assert(std::ranges::contiguous_range<silly::Array<int, 0>>);
	static_assert(std::ranges::sized_range<silly::Array<int, 0>>);
	EXPECT_EQ(std::ranges::size(zero), 0u);
	EXPECT_TRUE(std::ranges::empty(zero));

	std::span<int> view(zero);
	EXPECT_TRUE(view.empty());
}

TEST(Array, ZeroSizeAtAlwaysThrows)
{
	silly::Array<int, 0> zero{};
	const silly::Array<int, 0>& constZero = zero;
	EXPECT_THROW(static_cast<void>(zero.at(0)), std::out_of_range);
	EXPECT_THROW(static_cast<void>(zero.at(1)), std::out_of_range);
	EXPECT_THROW(static_cast<void>(zero.at(std::numeric_limits<std::size_t>::max())), std::out_of_range);
	EXPECT_THROW(static_cast<void>(constZero.at(0)), std::out_of_range);
	EXPECT_THROW(static_cast<void>(constZero.at(1)), std::out_of_range);
}

TEST(Array, ZeroSizeFillDoesNothing)
{
	silly::Array<Counted, 0> values{};
	const Counted filler(5);
	s_counts = {};

	values.fill(filler);
	EXPECT_EQ(s_counts.copyAssignments, 0);
	EXPECT_EQ(s_counts.moveAssignments, 0);
	EXPECT_EQ(s_counts.copyConstructions, 0);
	EXPECT_EQ(s_counts.moveConstructions, 0);
	EXPECT_TRUE(values.empty());
}

TEST(Array, ZeroSizeSwapDoesNothingAndIsNoexcept)
{
	using Adl = silly::Array<AdlSwappable, 0>;
	using Throwing = silly::Array<ThrowingSwap, 0>;
	using Unswappable = silly::Array<NotSwappable, 0>;

	static_assert(noexcept(std::declval<Throwing&>().swap(std::declval<Throwing&>())));
	static_assert(std::is_nothrow_swappable_v<Throwing>);
	static_assert(noexcept(std::declval<Unswappable&>().swap(std::declval<Unswappable&>())));
	static_assert(std::is_nothrow_swappable_v<Unswappable>);

	Adl first{};
	Adl second{};
	s_adlSwaps = 0;

	first.swap(second);
	swap(first, second);
	EXPECT_EQ(s_adlSwaps, 0);
	EXPECT_TRUE(first.empty());
	EXPECT_TRUE(second.empty());
}

TEST(Array, ZeroSizeArraysCompareEqual)
{
	const silly::Array<int, 0> first{};
	const silly::Array<int, 0> second{};
	EXPECT_TRUE(first == second);
	EXPECT_FALSE(first != second);
	EXPECT_FALSE(first < second);
	EXPECT_TRUE(first <= second);
	EXPECT_FALSE(first > second);
	EXPECT_TRUE(first >= second);
	EXPECT_TRUE((first <=> second) == std::strong_ordering::equal);

	static_assert(std::is_same_v<std::compare_three_way_result_t<silly::Array<int, 0>>, std::strong_ordering>);
	static_assert(std::is_same_v<std::compare_three_way_result_t<silly::Array<double, 0>>, std::partial_ordering>);

	const silly::Array<double, 0> noDoubles{};
	const silly::Array<double, 0> moreNoDoubles{};
	EXPECT_TRUE((noDoubles <=> moreNoDoubles) == std::partial_ordering::equivalent);
}

TEST(Array, ZeroSizeNoexceptMatchesTheGeneralCase)
{
	using Zero = silly::Array<int, 0>;
	static_assert(noexcept(std::declval<Zero&>()[0]));
	static_assert(noexcept(std::declval<const Zero&>()[0]));
	static_assert(noexcept(std::declval<Zero&>().front()));
	static_assert(noexcept(std::declval<const Zero&>().front()));
	static_assert(noexcept(std::declval<Zero&>().back()));
	static_assert(noexcept(std::declval<const Zero&>().back()));
	static_assert(noexcept(std::declval<Zero&>().data()));
	static_assert(noexcept(std::declval<const Zero&>().data()));
	static_assert(noexcept(std::declval<const Zero&>().size()));
	static_assert(noexcept(std::declval<const Zero&>().max_size()));
	static_assert(noexcept(std::declval<const Zero&>().empty()));
	static_assert(noexcept(std::declval<Zero&>().begin()));
	static_assert(noexcept(std::declval<const Zero&>().begin()));
	static_assert(noexcept(std::declval<Zero&>().end()));
	static_assert(noexcept(std::declval<const Zero&>().end()));
	static_assert(noexcept(std::declval<const Zero&>().cbegin()));
	static_assert(noexcept(std::declval<const Zero&>().cend()));

	static_assert(!noexcept(std::declval<Zero&>().at(0)));
	static_assert(!noexcept(std::declval<const Zero&>().at(0)));
	static_assert(!noexcept(std::declval<Zero&>().fill(0)));
}

TEST(Array, ZeroSizeWorksInConstantExpressions)
{
	static constexpr silly::Array<int, 0> first{};
	static constexpr silly::Array<int, 0> second{};
	static_assert(first.size() == 0);
	static_assert(first.max_size() == 0);
	static_assert(first.empty());
	static_assert(first.begin() == first.end());
	static_assert(first.cbegin() == first.cend());
	static_assert(first == second);
	static_assert(!(first < second));
	static_assert((first <=> second) == std::strong_ordering::equal);

	constexpr bool fillAndSwapWork = [] {
		silly::Array<int, 0> left{};
		silly::Array<int, 0> right{};
		left.fill(7);
		left.swap(right);
		swap(left, right);
		return left.empty() && left == right && left.begin() == left.end();
	}();
	static_assert(fillAndSwapWork);
	EXPECT_TRUE(fillAndSwapWork);
}

TEST(Array, DeductionGuideDeducesTypeAndSize)
{
	silly::Array numbers{ 1, 2, 3 };
	static_assert(std::is_same_v<decltype(numbers), silly::Array<int, 3>>);
	EXPECT_EQ(numbers[0], 1);
	EXPECT_EQ(numbers[2], 3);

	silly::Array copyListInitialized = { 1.5, 2.5 };
	static_assert(std::is_same_v<decltype(copyListInitialized), silly::Array<double, 2>>);
	EXPECT_EQ(copyListInitialized[1], 2.5);

	silly::Array strings{ std::string("a"), std::string("b"), std::string("c"), std::string("d") };
	static_assert(std::is_same_v<decltype(strings), silly::Array<std::string, 4>>);
	EXPECT_EQ(strings[3], "d");
}

TEST(Array, DeductionGuideTakesArgumentsByValue)
{
	const int one = 1;
	const int two = 2;
	silly::Array fromConst{ one, two };
	static_assert(std::is_same_v<decltype(fromConst), silly::Array<int, 2>>);
	EXPECT_EQ(fromConst[1], 2);

	silly::Array words{ "hello", "hi" };
	static_assert(std::is_same_v<decltype(words), silly::Array<const char*, 2>>);
	EXPECT_STREQ(words[0], "hello");
	EXPECT_STREQ(words[1], "hi");
}

TEST(Array, TupleSizeIsTheArraySize)
{
	static_assert(std::tuple_size_v<silly::Array<int, 3>> == 3);
	static_assert(std::tuple_size_v<const silly::Array<int, 3>> == 3);
	static_assert(std::tuple_size_v<silly::Array<std::string, 1>> == 1);
	static_assert(std::tuple_size_v<silly::Array<int, 0>> == 0);
	static_assert(std::tuple_size_v<const silly::Array<int, 0>> == 0);

	static_assert(std::is_base_of_v<std::integral_constant<std::size_t, 3>, std::tuple_size<silly::Array<int, 3>>>);
	static_assert(std::is_same_v<decltype(std::tuple_size<silly::Array<int, 3>>::value), const std::size_t>);
}

TEST(Array, TupleElementIsTheElementType)
{
	static_assert(std::is_same_v<std::tuple_element_t<0, silly::Array<int, 3>>, int>);
	static_assert(std::is_same_v<std::tuple_element_t<2, silly::Array<int, 3>>, int>);
	static_assert(std::is_same_v<std::tuple_element_t<1, silly::Array<std::string, 2>>, std::string>);
	static_assert(std::is_same_v<std::tuple_element_t<0, const silly::Array<int, 3>>, const int>);
	static_assert(std::is_same_v<std::tuple_element_t<2, const silly::Array<int, 3>>, const int>);
}

TEST(Array, GetReturnsTheRightReferenceForEachValueCategory)
{
	silly::Array<int, 3> numbers{ 1, 2, 3 };
	const silly::Array<int, 3>& constNumbers = numbers;

	static_assert(std::is_same_v<decltype(silly::get<0>(numbers)), int&>);
	static_assert(std::is_same_v<decltype(silly::get<0>(constNumbers)), const int&>);
	static_assert(std::is_same_v<decltype(silly::get<0>(std::move(numbers))), int&&>);
	static_assert(std::is_same_v<decltype(silly::get<0>(std::move(constNumbers))), const int&&>);

	static_assert(noexcept(silly::get<0>(numbers)));
	static_assert(noexcept(silly::get<0>(constNumbers)));
	static_assert(noexcept(silly::get<0>(std::move(numbers))));
	static_assert(noexcept(silly::get<0>(std::move(constNumbers))));

	EXPECT_EQ(silly::get<0>(numbers), 1);
	EXPECT_EQ(silly::get<2>(constNumbers), 3);
	EXPECT_EQ(&silly::get<1>(numbers), &numbers[1]);
	EXPECT_EQ(&silly::get<1>(constNumbers), &numbers[1]);

	silly::get<1>(numbers) = 20;
	EXPECT_EQ(numbers[1], 20);
}

TEST(Array, GetOnAnRvalueMovesOutOfTheElement)
{
	silly::Array<std::unique_ptr<int>, 2> pointers{ std::make_unique<int>(1), std::make_unique<int>(2) };
	std::unique_ptr<int> taken = silly::get<0>(std::move(pointers));
	ASSERT_NE(taken.get(), nullptr);
	EXPECT_EQ(*taken, 1);
	EXPECT_EQ(pointers[0].get(), nullptr);
	EXPECT_NE(pointers[1].get(), nullptr);

	silly::Array<Counted, 2> values{ Counted(1), Counted(2) };
	s_counts = {};
	Counted moved = silly::get<1>(std::move(values));
	EXPECT_EQ(s_counts.moveConstructions, 1);
	EXPECT_EQ(s_counts.copyConstructions, 0);
	EXPECT_EQ(moved.Value(), 2);

	const silly::Array<Counted, 1> constValues{ Counted(3) };
	s_counts = {};
	Counted copied = silly::get<0>(std::move(constValues));
	EXPECT_EQ(s_counts.copyConstructions, 1);
	EXPECT_EQ(s_counts.moveConstructions, 0);
	EXPECT_EQ(copied.Value(), 3);
}

TEST(Array, UnqualifiedGetIsFoundByAdl)
{
	silly::Array<int, 3> numbers{ 1, 2, 3 };
	EXPECT_EQ(get<0>(numbers), 1);
	EXPECT_EQ(get<2>(numbers), 3);

	get<1>(numbers) = 20;
	EXPECT_EQ(numbers[1], 20);

	silly::Array<std::string, 2> words{ "a", "b" };
	EXPECT_EQ(get<1>(words), "b");
}

TEST(Array, StructuredBindingsByValueCopy)
{
	silly::Array<int, 3> numbers{ 1, 2, 3 };
	auto [x, y, z] = numbers;
	static_assert(std::is_same_v<decltype(x), int>);
	EXPECT_EQ(x, 1);
	EXPECT_EQ(y, 2);
	EXPECT_EQ(z, 3);
	EXPECT_NE(&x, &numbers[0]);

	x = 10;
	EXPECT_EQ(numbers[0], 1);
}

TEST(Array, StructuredBindingsByReferenceReferToTheElements)
{
	silly::Array<int, 3> numbers{ 1, 2, 3 };
	auto& [x, y, z] = numbers;
	static_assert(std::is_same_v<decltype(x), int>);
	EXPECT_EQ(&x, &numbers[0]);
	EXPECT_EQ(&y, &numbers[1]);
	EXPECT_EQ(&z, &numbers[2]);

	y = 20;
	EXPECT_EQ(numbers[1], 20);
}

TEST(Array, ConstStructuredBindingsGiveConstAccess)
{
	silly::Array<int, 3> numbers{ 1, 2, 3 };
	const auto& [x, y, z] = numbers;
	static_assert(std::is_same_v<decltype(x), const int>);
	static_assert(std::is_same_v<decltype(z), const int>);
	EXPECT_EQ(&x, &numbers[0]);
	EXPECT_EQ(y, 2);

	numbers[2] = 30;
	EXPECT_EQ(z, 30);
}

TEST(Array, GetAndStructuredBindingsWorkInConstantExpressions)
{
	static constexpr silly::Array<int, 3> numbers{ 1, 2, 3 };
	static_assert(silly::get<0>(numbers) == 1);
	static_assert(silly::get<2>(numbers) == 3);
	static_assert(silly::get<1>(std::move(numbers)) == 2);

	static constexpr silly::Array deduced{ 4, 5 };
	static_assert(std::is_same_v<decltype(deduced), const silly::Array<int, 2>>);
	static_assert(deduced[1] == 5);

	constexpr int sum = [] {
		silly::Array<int, 3> local{ 1, 2, 3 };
		auto& [x, y, z] = local;
		x = 10;
		y += 10;
		silly::get<2>(local) = 30;
		const auto [a, b, c] = local;
		return a + b + c + z;
	}();
	static_assert(sum == 82);
	EXPECT_EQ(sum, 82);
}

#ifndef NDEBUG

TEST(Array, SubscriptOutOfRangeAssertsInDebug)
{
	silly::Array<int, 3> numbers{ 1, 2, 3 };
	std::size_t index = numbers.size();
	EXPECT_EXIT(static_cast<void>(numbers[index]), ::testing::ExitedWithCode(3), "");
}

TEST(Array, ConstSubscriptOutOfRangeAssertsInDebug)
{
	const silly::Array<int, 3> numbers{ 1, 2, 3 };
	std::size_t index = numbers.size();
	EXPECT_EXIT(static_cast<void>(numbers[index]), ::testing::ExitedWithCode(3), "");
}

TEST(Array, ZeroSizeSubscriptAssertsInDebug)
{
	silly::Array<int, 0> zero{};
	const silly::Array<int, 0>& constZero = zero;
	std::size_t index = 0;
	EXPECT_EXIT(static_cast<void>(zero[index]), ::testing::ExitedWithCode(3), "");
	EXPECT_EXIT(static_cast<void>(constZero[index]), ::testing::ExitedWithCode(3), "");
}

TEST(Array, ZeroSizeFrontAssertsInDebug)
{
	silly::Array<int, 0> zero{};
	const silly::Array<int, 0>& constZero = zero;
	EXPECT_EXIT(static_cast<void>(zero.front()), ::testing::ExitedWithCode(3), "");
	EXPECT_EXIT(static_cast<void>(constZero.front()), ::testing::ExitedWithCode(3), "");
}

TEST(Array, ZeroSizeBackAssertsInDebug)
{
	silly::Array<int, 0> zero{};
	const silly::Array<int, 0>& constZero = zero;
	EXPECT_EXIT(static_cast<void>(zero.back()), ::testing::ExitedWithCode(3), "");
	EXPECT_EXIT(static_cast<void>(constZero.back()), ::testing::ExitedWithCode(3), "");
}

#endif // !NDEBUG
