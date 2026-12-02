#pragma once

#include <sillylib/assert.h>

#include <compare>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace silly {

	template<typename T>
	struct DefaultDelete {
		DefaultDelete() noexcept = default;

		template<typename U>
			requires std::is_convertible_v<U*, T*>
		DefaultDelete(const DefaultDelete<U>&) noexcept
		{}

		void operator()(T* ptr) const noexcept
		{
			static_assert(sizeof(T) > 0, "Can't delete an incomplete type");
			delete ptr;
		}
	};

	template<typename T>
	struct DefaultDelete<T[]> {
		void operator()(T* ptr) const noexcept
		{
			static_assert(sizeof(T) > 0, "Can't delete an incomplete type");
			delete[] ptr;
		}
	};

	template<typename Deleter>
	concept DefaultConstructibleDeleter = std::is_default_constructible_v<Deleter> && !std::is_pointer_v<Deleter>;

	template<typename T, typename Deleter = DefaultDelete<T>>
	class UniquePtr {
	public:
		using element_type = T;
		using pointer = T*;
		using deleter_type = Deleter;

		UniquePtr() noexcept
			requires DefaultConstructibleDeleter<Deleter>
			:
			m_Pointer(nullptr), m_Deleter()
		{}
		UniquePtr(std::nullptr_t) noexcept
			requires DefaultConstructibleDeleter<Deleter>
			:
			m_Pointer(nullptr), m_Deleter()
		{}
		explicit UniquePtr(pointer ptr) noexcept
			requires DefaultConstructibleDeleter<Deleter>
			:
			m_Pointer(ptr), m_Deleter()
		{}

		UniquePtr(pointer ptr, const Deleter& deleter) noexcept :
			m_Pointer(ptr), m_Deleter(deleter) {}
		UniquePtr(pointer ptr, Deleter&& deleter) noexcept :
			m_Pointer(ptr), m_Deleter(std::move(deleter)) {}

		~UniquePtr()
		{
			if (m_Pointer != nullptr)
			{
				m_Deleter(m_Pointer);
			}
		}

		UniquePtr(const UniquePtr&) = delete;
		UniquePtr& operator=(const UniquePtr&) = delete;

		template<typename U, typename E>
			requires(!std::is_array_v<U>
						&& std::is_convertible_v<U*, T*>
						&& std::is_convertible_v<E, Deleter>)
		UniquePtr(UniquePtr<U, E>&& other) noexcept :
			m_Pointer(other.release()), m_Deleter(std::move(other.get_deleter()))
		{}
		template<typename U, typename E>
			requires(!std::is_array_v<U>
				&& std::is_convertible_v<U*, T*>
				&& std::is_convertible_v<E, Deleter>)
		UniquePtr& operator=(UniquePtr<U, E>&& other) noexcept
		{
			reset(other.release());
			m_Deleter = std::move(other.get_deleter());
			return *this;
		}
		UniquePtr& operator=(std::nullptr_t) noexcept
		{
			reset();
			return *this;
		}

		pointer get() const noexcept
		{
			return m_Pointer;
		}
		Deleter& get_deleter() noexcept
		{
			return m_Deleter;
		}
		const Deleter& get_deleter() const noexcept
		{
			return m_Deleter;
		}
		pointer release() noexcept
		{
			return std::exchange(m_Pointer, nullptr);
		}
		void reset(pointer ptr = nullptr) noexcept
		{
			pointer old{ std::exchange(m_Pointer, ptr) };
			if (old != nullptr)
			{
				m_Deleter(old);
			}
		}
		void swap(UniquePtr& other) noexcept
		{
			std::swap(m_Pointer, other.m_Pointer);
			std::swap(m_Deleter, other.m_Deleter);
		}

		T& operator*() const noexcept
		{
			SILLY_ASSERT(m_Pointer != nullptr, "Dereferencing an empty UniquePtr");
			return *m_Pointer;
		}

		pointer operator->() const noexcept
		{
			SILLY_ASSERT(m_Pointer != nullptr, "operator-> on an empty UniquePtr");
			return m_Pointer;
		}

		explicit operator bool() const noexcept
		{
			return m_Pointer != nullptr;
		}

	private:
		pointer m_Pointer{ nullptr };
		[[msvc::no_unique_address]] Deleter m_Deleter;
	};

	template<typename T, typename Deleter>
	class UniquePtr<T[], Deleter> {
	public:
		using element_type = T;
		using pointer = T*;
		using deleter_type = Deleter;

		UniquePtr() noexcept
			requires DefaultConstructibleDeleter<Deleter>
			:
			m_Pointer(nullptr), m_Deleter()
		{}
		UniquePtr(std::nullptr_t) noexcept
			requires DefaultConstructibleDeleter<Deleter>
			:
			m_Pointer(nullptr), m_Deleter()
		{}
		explicit UniquePtr(pointer ptr) noexcept
			requires DefaultConstructibleDeleter<Deleter>
			:
			m_Pointer(ptr), m_Deleter()
		{}

		UniquePtr(pointer ptr, const Deleter& deleter) noexcept :
			m_Pointer(ptr), m_Deleter(deleter) {}
		UniquePtr(pointer ptr, Deleter&& deleter) noexcept :
			m_Pointer(ptr), m_Deleter(std::move(deleter)) {}

		template<typename U>
		explicit UniquePtr(U*) = delete;
		template<typename U>
		UniquePtr(U*, const Deleter&) = delete;
		template<typename U>
		UniquePtr(U*, Deleter&&) = delete;

		~UniquePtr()
		{
			if (m_Pointer != nullptr)
			{
				m_Deleter(m_Pointer);
			}
		}

		UniquePtr(const UniquePtr&) = delete;
		UniquePtr& operator=(const UniquePtr&) = delete;

		UniquePtr(UniquePtr&& other) noexcept :
			m_Pointer(other.release()), m_Deleter(std::move(other.m_Deleter)) {}
		UniquePtr& operator=(UniquePtr&& other) noexcept
		{
			if (this != &other)
			{
				reset(other.release());
				m_Deleter = std::move(other.m_Deleter);
			}
			return *this;
		}
		UniquePtr& operator=(std::nullptr_t) noexcept
		{
			reset();
			return *this;
		}

		pointer get() const noexcept { return m_Pointer; }
		Deleter& get_deleter() noexcept { return m_Deleter; }
		const Deleter& get_deleter() const noexcept { return m_Deleter; }
		pointer release() noexcept { return std::exchange(m_Pointer, nullptr); }
		void reset(pointer ptr = nullptr) noexcept
		{
			pointer old{ std::exchange(m_Pointer, ptr) };
			if (old != nullptr)
			{
				m_Deleter(old);
			}
		}

		template<typename U>
		void reset(U*) = delete;

		void swap(UniquePtr& other) noexcept
		{
			std::swap(m_Pointer, other.m_Pointer);
			std::swap(m_Deleter, other.m_Deleter);
		}

		T& operator[](std::size_t index) const noexcept
		{
			SILLY_ASSERT(m_Pointer != nullptr, "Indexing an empty UniquePtr");
			return m_Pointer[index];
		}

		explicit operator bool() const noexcept { return m_Pointer != nullptr; }

	private:
		pointer m_Pointer;
		[[msvc::no_unique_address]] Deleter m_Deleter;
	};

	template<typename T, typename Deleter>
	void swap(UniquePtr<T, Deleter>& left, UniquePtr<T, Deleter>& right) noexcept
	{
		left.swap(right);
	}

	template<typename T, typename... Args>
		requires(!std::is_array_v<T>)
	UniquePtr<T> make_unique(Args&&... args)
	{
		return UniquePtr<T>(new T(std::forward<Args>(args)...));
	}

	template<typename T>
		requires(std::is_unbounded_array_v<T>)
	UniquePtr<T> make_unique(std::size_t count)
	{
		return UniquePtr<T>(new std::remove_extent_t<T>[count]());
	}

	template<typename T, typename... Args>
		requires(std::is_bounded_array_v<T>)
	UniquePtr<T> make_unique(Args&&... args) = delete;

	template<typename T, typename Deleter>
	bool operator==(const UniquePtr<T, Deleter>& ptr, std::nullptr_t) noexcept
	{
		return ptr.get() == nullptr;
	}

	template<typename T1, typename D1, typename T2, typename D2>
	bool operator==(const UniquePtr<T1, D1>& left, const UniquePtr<T2, D2>& right)
	{
		return left.get() == right.get();
	}

	template<typename T1, typename D1, typename T2, typename D2>
	auto operator<=>(const UniquePtr<T1, D1>& left, const UniquePtr<T2, D2>& right)
	{
		return std::compare_three_way{}(left.get(), right.get());
	}

}
