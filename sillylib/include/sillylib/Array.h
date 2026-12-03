#pragma once

#include <sillylib/assert.h>

#include <compare>
#include <concepts>
#include <cstddef>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace silly {

	template<typename T>
	concept LessThanComparable = requires(const T& left, const T& right) {
		{ left < right } -> std::convertible_to<bool>;
	};

	template<LessThanComparable T>
	constexpr auto SynthThreeWay(const T& left, const T& right)
	{
		if constexpr (std::three_way_comparable<T>)
		{
			return left <=> right;
		}
		else
		{
			if (left < right)
			{
				return std::weak_ordering::less;
			}
			if (right < left)
			{
				return std::weak_ordering::greater;
			}
			return std::weak_ordering::equivalent;
		}
	}

	template<typename T>
	using SynthThreeWayResult = decltype(SynthThreeWay(std::declval<const T&>(), std::declval<const T&>()));

	template<typename T, std::size_t Size>
	struct Array {
		using value_type = T;
		using size_type = std::size_t;
		using difference_type = std::ptrdiff_t;
		using reference = T&;
		using const_reference = const T&;
		using pointer = T*;
		using const_pointer = const T*;
		using iterator = pointer;
		using const_iterator = const_pointer;

		[[nodiscard]] constexpr size_type size() const noexcept { return Size; }
		[[nodiscard]] constexpr size_type max_size() const noexcept { return Size; }
		[[nodiscard]] constexpr bool empty() const noexcept { return Size == 0; }

		[[nodiscard]] constexpr reference operator[](size_type position) noexcept
		{
			SILLY_ASSERT(position < Size, "Array subscript out of range");
			return m_Elements[position];
		}
		[[nodiscard]] constexpr const_reference operator[](size_type position) const noexcept
		{
			SILLY_ASSERT(position < Size, "Array subscript out of range");
			return m_Elements[position];
		}

		[[nodiscard]] constexpr reference at(size_type position)
		{
			if (position >= Size)
			{
				throw std::out_of_range("Invalid silly::Array subscript");
			}
			return m_Elements[position];
		}
		[[nodiscard]] constexpr const_reference at(size_type position) const
		{
			if (position >= Size)
			{
				throw std::out_of_range("Invalid silly::Array subscript");
			}
			return m_Elements[position];
		}

		[[nodiscard]] constexpr reference front() noexcept { return m_Elements[0]; }
		[[nodiscard]] constexpr const_reference front() const noexcept { return m_Elements[0]; }
		[[nodiscard]] constexpr reference back() noexcept { return m_Elements[Size - 1]; }
		[[nodiscard]] constexpr const_reference back() const noexcept { return m_Elements[Size - 1]; }

		[[nodiscard]] constexpr pointer data() noexcept { return m_Elements; }
		[[nodiscard]] constexpr const_pointer data() const noexcept { return m_Elements; }

		constexpr iterator begin() noexcept { return m_Elements; }
		constexpr const_iterator begin() const noexcept { return m_Elements; }
		constexpr iterator end() noexcept { return m_Elements + Size; }
		constexpr const_iterator end() const noexcept { return m_Elements + Size; }

		constexpr const_iterator cbegin() const noexcept { return begin(); }
		constexpr const_iterator cend() const noexcept { return end(); }

		constexpr void fill(const T& value)
		{
			for (T& element : m_Elements)
			{
				element = value;
			}
		}

		constexpr void swap(Array& other) noexcept(std::is_nothrow_swappable_v<T>)
		{
			using std::swap;
			for (size_type index{}; index < Size; index++)
			{
				swap(m_Elements[index], other.m_Elements[index]);
			}
		}

		value_type m_Elements[Size];
	};

	template<typename T>
	struct Array<T, 0> {
		using value_type = T;
		using size_type = std::size_t;
		using difference_type = std::ptrdiff_t;
		using reference = T&;
		using const_reference = const T&;
		using pointer = T*;
		using const_pointer = const T*;
		using iterator = pointer;
		using const_iterator = const_pointer;

		[[nodiscard]] constexpr size_type size() const noexcept { return 0; }
		[[nodiscard]] constexpr size_type max_size() const noexcept { return 0; }
		[[nodiscard]] constexpr bool empty() const noexcept { return true; }

		[[nodiscard]] constexpr reference operator[]([[maybe_unused]] size_type position) noexcept
		{
			SILLY_ASSERT(false, "Array<T, 0> has no elements");
			return *data();
		}
		[[nodiscard]] constexpr const_reference operator[]([[maybe_unused]] size_type position) const noexcept
		{
			SILLY_ASSERT(false, "Array<T, 0> has no elements");
			return *data();
		}

		[[nodiscard]] constexpr reference at([[maybe_unused]] size_type position)
		{
			throw std::out_of_range("Invalid silly::Array subscript");
		}
		[[nodiscard]] constexpr const_reference at([[maybe_unused]] size_type position) const
		{
			throw std::out_of_range("Invalid silly::Array subscript");
		}

		[[nodiscard]] constexpr reference front() noexcept
		{
			SILLY_ASSERT(false, "front() on an Array<T, 0>");
			return *data();
		}
		[[nodiscard]] constexpr const_reference front() const noexcept
		{
			SILLY_ASSERT(false, "front() on an Array<T, 0>");
			return *data();
		}
		[[nodiscard]] constexpr reference back() noexcept
		{
			SILLY_ASSERT(false, "front() on an Array<T, 0>");
			return *data();
		}
		[[nodiscard]] constexpr const_reference back() const noexcept
		{
			SILLY_ASSERT(false, "front() on an Array<T, 0>");
			return *data();
		}

		[[nodiscard]] constexpr pointer data() noexcept { return nullptr; }
		[[nodiscard]] constexpr const_pointer data() const noexcept { return nullptr; }

		constexpr iterator begin() noexcept { return nullptr; }
		constexpr const_iterator begin() const noexcept { return nullptr; }
		constexpr iterator end() noexcept { return nullptr; }
		constexpr const_iterator end() const noexcept { return nullptr; }

		constexpr const_iterator cbegin() const noexcept { return nullptr; }
		constexpr const_iterator cend() const noexcept { return nullptr; }

		constexpr void fill([[maybe_unused]] const T& value) {}

		constexpr void swap([[maybe_unused]] Array& other) noexcept {}
	};

	template<typename First, typename... Rest>
	struct EnforceSame {
		static_assert((std::is_same_v<First, Rest> && ...), "silly::Array deduction needs every element to have the same type");
		using type = First;
	};

	template<typename First, typename... Rest>
	Array(First, Rest...) -> Array<typename EnforceSame<First, Rest...>::type, 1 + sizeof...(Rest)>;

	template<typename T, std::size_t Size>
		requires(Size == 0 || std::is_swappable_v<T>)
	constexpr void swap(Array<T, Size>& left, Array<T, Size>& right) noexcept(noexcept(left.swap(right)))
	{
		left.swap(right);
	}

	template<typename T, std::size_t Size>
	[[nodiscard]] constexpr bool operator==(const Array<T, Size>& left, const Array<T, Size>& right)
	{
		for (std::size_t index{}; index < Size; index++)
		{
			if (!(left[index] == right[index]))
			{
				return false;
			}
		}
		return true;
	}

	template<typename T, std::size_t Size>
	[[nodiscard]] constexpr SynthThreeWayResult<T> operator<=>(const Array<T, Size>& left, const Array<T, Size>& right)
	{
		for (std::size_t index{}; index < Size; index++)
		{
			if (auto result{ SynthThreeWay(left[index], right[index]) }; result != 0)
			{
				return result;
			}
		}
		return std::strong_ordering::equal;
	}

	template<std::size_t Index, typename T, std::size_t Size>
	[[nodiscard]] constexpr T& get(Array<T, Size>& array) noexcept
	{
		static_assert(Index < Size, "silly::get index out of bounds");
		return array[Index];
	}

	template<std::size_t Index, typename T, std::size_t Size>
	[[nodiscard]] constexpr const T& get(const Array<T, Size>& array) noexcept
	{
		static_assert(Index < Size, "silly::get index out of bounds");
		return array[Index];
	}

	template<std::size_t Index, typename T, std::size_t Size>
	[[nodiscard]] constexpr T&& get(Array<T, Size>&& array) noexcept
	{
		static_assert(Index < Size, "silly::get index out of bounds");
		return std::move(array[Index]);
	}

	template<std::size_t Index, typename T, std::size_t Size>
	[[nodiscard]] constexpr const T&& get(const Array<T, Size>&& array) noexcept
	{
		static_assert(Index < Size, "silly::get index out of bounds");
		return std::move(array[Index]);
	}

}

namespace std {

	template<typename T, std::size_t Size>
	struct tuple_size<silly::Array<T, Size>> : std::integral_constant<std::size_t, Size> {};

	template<std::size_t Index, typename T, std::size_t Size>
	struct tuple_element<Index, silly::Array<T, Size>> {
		static_assert(Index < Size, "silly::Array tuple_element index out of bounds");
		using type = T;
	};

}