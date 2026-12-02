#include "pch.h"

#include <sillylib/UniquePtr.h>

namespace {
	class Tracked {
	public:
		explicit Tracked(int& destructions, int value = 0) :
			m_destructions(&destructions), m_value(value)
		{}

		~Tracked() { ++*m_destructions; }

		Tracked(const Tracked&) = delete;
		Tracked& operator=(const Tracked&) = delete;

		int Value() const { return m_value; }
		void SetValue(int value) { m_value = value; }

	private:
		int* m_destructions;
		int m_value;
	};

	class WatchesOwner {
	public:
		WatchesOwner(const silly::UniquePtr<WatchesOwner>& owner, WatchesOwner*& seen) :
			m_owner(&owner), m_seen(&seen)
		{}

		~WatchesOwner() { *m_seen = m_owner->get(); }

		WatchesOwner(const WatchesOwner&) = delete;
		WatchesOwner& operator=(const WatchesOwner&) = delete;

	private:
		const silly::UniquePtr<WatchesOwner>* m_owner;
		WatchesOwner** m_seen;
	};

	struct DeleteRecord {
		int calls = 0;
		const int* lastDeleted = nullptr;
		int lastDeleterId = 0;
	};

	class LoggingDeleter {
	public:
		explicit LoggingDeleter(DeleteRecord& record, int id = 0) :
			m_record(&record), m_id(id)
		{
		}

		void operator()(int* ptr) const noexcept
		{
			++m_record->calls;
			m_record->lastDeleted = ptr;
			m_record->lastDeleterId = m_id;
			delete ptr;
		}

		int Id() const { return m_id; }
		void SetId(int id) { m_id = id; }

	private:
		DeleteRecord* m_record;
		int m_id;
	};

	class MoveOnlyDeleter {
	public:
		explicit MoveOnlyDeleter(int& calls) :
			m_calls(&calls)
		{
		}

		MoveOnlyDeleter(MoveOnlyDeleter&&) noexcept = default;
		MoveOnlyDeleter& operator=(MoveOnlyDeleter&&) noexcept = default;
		MoveOnlyDeleter(const MoveOnlyDeleter&) = delete;
		MoveOnlyDeleter& operator=(const MoveOnlyDeleter&) = delete;

		void operator()(int* ptr) const noexcept
		{
			++*m_calls;
			delete ptr;
		}

	private:
		int* m_calls;
	};

	struct TrackedDeleter {
		void operator()(Tracked* ptr) const noexcept { delete ptr; }
	};

	using IntDeleterFunction = void (*)(int*);

	int s_functionDeleterCalls = 0;

	void DeleteInt(int* ptr)
	{
		++s_functionDeleterCalls;
		delete ptr;
	}

	class Widget {
	public:
		Widget();
		~Widget();

		Widget(const Widget&) = delete;
		Widget& operator=(const Widget&) = delete;

		int Value() const;

	private:
		class Impl;
		silly::UniquePtr<Impl> m_impl;
	};

	class Widget::Impl {
	public:
		int Value() const { return 42; }
	};

	Widget::Widget() :
		m_impl(new Impl)
	{
	}

	Widget::~Widget() = default;

	int Widget::Value() const
	{
		return m_impl->Value();
	}

	int s_elementConstructions = 0;
	int s_elementDestructions = 0;

	struct CountedElement {
		CountedElement() { ++s_elementConstructions; }
		~CountedElement() { ++s_elementDestructions; }
	};

	class ArrayLoggingDeleter {
	public:
		explicit ArrayLoggingDeleter(DeleteRecord& record, int id = 0) :
			m_record(&record), m_id(id)
		{
		}

		void operator()(int* ptr) const noexcept
		{
			++m_record->calls;
			m_record->lastDeleted = ptr;
			m_record->lastDeleterId = m_id;
			delete[] ptr;
		}

		int Id() const { return m_id; }

	private:
		DeleteRecord* m_record;
		int m_id;
	};

	int s_derivedDestructions = 0;

	struct Base {
		virtual ~Base() = default;
	};

	struct Derived : Base {
		~Derived() override { ++s_derivedDestructions; }
	};

	class BaseDeleter {
	public:
		explicit BaseDeleter(int id) :
			m_id(id)
		{
		}

		void operator()(Base* ptr) const noexcept { delete ptr; }

		int Id() const { return m_id; }

	private:
		int m_id;
	};

	struct NoOpDeleter {
		template<typename T>
		void operator()(T*) const noexcept
		{
		}
	};

	class ValueCategoryProbe {
	public:
		explicit ValueCategoryProbe(const std::string& text) :
			m_text(text), m_fromRvalue(false)
		{
		}

		explicit ValueCategoryProbe(std::string&& text) :
			m_text(std::move(text)), m_fromRvalue(true)
		{
		}

		const std::string& Text() const { return m_text; }
		bool FromRvalue() const { return m_fromRvalue; }

	private:
		std::string m_text;
		bool m_fromRvalue;
	};

	class BindsReference {
	public:
		BindsReference(int& target, int first, int second) :
			m_target(&target), m_sum(first + second)
		{
		}

		int* Target() const { return m_target; }
		int Sum() const { return m_sum; }

	private:
		int* m_target;
		int m_sum;
	};

	class ThrowsOnRequest {
	public:
		explicit ThrowsOnRequest(bool shouldThrow)
		{
			if (shouldThrow)
			{
				throw std::runtime_error("ThrowsOnRequest");
			}
		}
	};

	template<typename T, typename... Args>
	concept CanMakeUnique = requires(Args&&... args) { silly::make_unique<T>(std::forward<Args>(args)...); };

	template<typename Pointer>
	concept HasDereference = requires(Pointer& pointer) { *pointer; };

	template<typename Pointer>
	concept HasArrow = requires(Pointer& pointer) { pointer.operator->(); };

	template<typename Pointer>
	concept HasSubscript = requires(Pointer& pointer) { pointer[0]; };

	template<typename Pointer, typename Raw>
	concept CanResetFrom = requires(Pointer& pointer, Raw raw) { pointer.reset(raw); };
}

TEST(UniquePtr, DefaultConstructedIsEmpty)
{
	silly::UniquePtr<int> pointer;
	EXPECT_EQ(pointer.get(), nullptr);
	EXPECT_FALSE(pointer);
}

TEST(UniquePtr, ConstructedFromNullptrIsEmpty)
{
	silly::UniquePtr<int> pointer(nullptr);
	EXPECT_EQ(pointer.get(), nullptr);
	EXPECT_FALSE(pointer);
}

TEST(UniquePtr, NullptrConvertsImplicitly)
{
	static_assert(std::is_convertible_v<std::nullptr_t, silly::UniquePtr<int>>);
	silly::UniquePtr<int> pointer = nullptr;
	EXPECT_EQ(pointer.get(), nullptr);
}

TEST(UniquePtr, PointerConstructorIsExplicit)
{
	static_assert(std::is_constructible_v<silly::UniquePtr<int>, int*>);
	static_assert(!std::is_convertible_v<int*, silly::UniquePtr<int>>);
}

TEST(UniquePtr, GetReturnsTheOwnedPointer)
{
	int* raw = new int(42);
	silly::UniquePtr<int> pointer(raw);
	EXPECT_EQ(pointer.get(), raw);
	EXPECT_TRUE(pointer);
}

TEST(UniquePtr, DestructorDeletesTheObject)
{
	int destructions = 0;
	{
		silly::UniquePtr<Tracked> pointer(new Tracked(destructions));
		EXPECT_EQ(destructions, 0);
	}
	EXPECT_EQ(destructions, 1);
}

TEST(UniquePtr, DereferenceGivesTheObject)
{
	silly::UniquePtr<int> pointer(new int(42));
	EXPECT_EQ(*pointer, 42);
	*pointer = 7;
	EXPECT_EQ(*pointer, 7);
}

TEST(UniquePtr, ArrowAccessesMembers)
{
	int destructions = 0;
	silly::UniquePtr<Tracked> pointer(new Tracked(destructions, 5));
	EXPECT_EQ(pointer->Value(), 5);
	pointer->SetValue(9);
	EXPECT_EQ(pointer->Value(), 9);
}

TEST(UniquePtr, ConstnessIsShallow)
{
	const silly::UniquePtr<int> pointer(new int(1));
	*pointer = 2;
	EXPECT_EQ(*pointer, 2);
	static_assert(std::is_same_v<decltype(*pointer), int&>);
	static_assert(std::is_same_v<decltype(pointer.operator->()), int*>);
	static_assert(std::is_same_v<decltype(pointer.get()), int*>);
}

TEST(UniquePtr, BoolConversionIsExplicit)
{
	static_assert(std::is_constructible_v<bool, silly::UniquePtr<int>>);
	static_assert(!std::is_convertible_v<silly::UniquePtr<int>, bool>);
}

TEST(UniquePtr, IsNotCopyable)
{
	static_assert(!std::is_copy_constructible_v<silly::UniquePtr<int>>);
	static_assert(!std::is_copy_assignable_v<silly::UniquePtr<int>>);
}

TEST(UniquePtr, IsTheSizeOfARawPointer)
{
	static_assert(sizeof(silly::UniquePtr<int>) == sizeof(int*));
}

TEST(UniquePtr, MemberTypes)
{
	static_assert(std::is_same_v<silly::UniquePtr<int>::element_type, int>);
	static_assert(std::is_same_v<silly::UniquePtr<int>::pointer, int*>);
}

TEST(UniquePtr, BasicsAreNoexcept)
{
	using Pointer = silly::UniquePtr<int>;
	static_assert(std::is_nothrow_default_constructible_v<Pointer>);
	static_assert(std::is_nothrow_constructible_v<Pointer, std::nullptr_t>);
	static_assert(std::is_nothrow_constructible_v<Pointer, int*>);
	static_assert(std::is_nothrow_destructible_v<Pointer>);
	static_assert(noexcept(std::declval<const Pointer&>().get()));
	static_assert(noexcept(*std::declval<const Pointer&>()));
	static_assert(noexcept(std::declval<const Pointer&>().operator->()));
	static_assert(noexcept(static_cast<bool>(std::declval<const Pointer&>())));
}

TEST(UniquePtr, MoveConstructorTransfersOwnership)
{
	int destructions = 0;
	Tracked* raw = new Tracked(destructions);
	{
		silly::UniquePtr<Tracked> source(raw);
		silly::UniquePtr<Tracked> target(std::move(source));
		EXPECT_EQ(target.get(), raw);
		EXPECT_EQ(source.get(), nullptr);
		EXPECT_FALSE(source);
		EXPECT_EQ(destructions, 0);
	}
	EXPECT_EQ(destructions, 1);
}

TEST(UniquePtr, MoveAssignmentDestroysTheOldObjectAndTakesTheNewOne)
{
	int oldDestructions = 0;
	int newDestructions = 0;
	Tracked* raw = new Tracked(newDestructions);
	{
		silly::UniquePtr<Tracked> target(new Tracked(oldDestructions));
		silly::UniquePtr<Tracked> source(raw);
		target = std::move(source);
		EXPECT_EQ(oldDestructions, 1);
		EXPECT_EQ(newDestructions, 0);
		EXPECT_EQ(target.get(), raw);
		EXPECT_EQ(source.get(), nullptr);
	}
	EXPECT_EQ(oldDestructions, 1);
	EXPECT_EQ(newDestructions, 1);
}

TEST(UniquePtr, MoveAssignmentIntoAnEmptyPointer)
{
	int destructions = 0;
	Tracked* raw = new Tracked(destructions);
	silly::UniquePtr<Tracked> target;
	silly::UniquePtr<Tracked> source(raw);
	target = std::move(source);
	EXPECT_EQ(target.get(), raw);
	EXPECT_EQ(source.get(), nullptr);
	EXPECT_EQ(destructions, 0);
}

TEST(UniquePtr, SelfMoveAssignmentKeepsTheObject)
{
	int destructions = 0;
	Tracked* raw = new Tracked(destructions);
	silly::UniquePtr<Tracked> pointer(raw);
	silly::UniquePtr<Tracked>& alias = pointer;
	pointer = std::move(alias);
	EXPECT_EQ(pointer.get(), raw);
	EXPECT_EQ(destructions, 0);
}

TEST(UniquePtr, AssigningNullptrDestroysTheObject)
{
	int destructions = 0;
	silly::UniquePtr<Tracked> pointer(new Tracked(destructions));
	pointer = nullptr;
	EXPECT_EQ(destructions, 1);
	EXPECT_EQ(pointer.get(), nullptr);
}

TEST(UniquePtr, AssignmentsReturnThemselves)
{
	silly::UniquePtr<int> target;
	silly::UniquePtr<int> source(new int(1));
	static_assert(std::is_same_v<decltype(target = std::move(source)), silly::UniquePtr<int>&>);
	static_assert(std::is_same_v<decltype(target = nullptr), silly::UniquePtr<int>&>);
	EXPECT_EQ(&(target = std::move(source)), &target);
	EXPECT_EQ(&(target = nullptr), &target);
}

TEST(UniquePtr, ReleaseGivesUpOwnershipWithoutDestroying)
{
	int destructions = 0;
	Tracked* raw = new Tracked(destructions);
	{
		silly::UniquePtr<Tracked> pointer(raw);
		Tracked* released = pointer.release();
		EXPECT_EQ(released, raw);
		EXPECT_EQ(pointer.get(), nullptr);
		EXPECT_FALSE(pointer);
		EXPECT_EQ(pointer.release(), nullptr);
	}
	EXPECT_EQ(destructions, 0);
	delete raw;
	EXPECT_EQ(destructions, 1);
}

TEST(UniquePtr, ResetDestroysTheOldObjectAndOwnsTheNewOne)
{
	int oldDestructions = 0;
	int newDestructions = 0;
	Tracked* raw = new Tracked(newDestructions);
	{
		silly::UniquePtr<Tracked> pointer(new Tracked(oldDestructions));
		pointer.reset(raw);
		EXPECT_EQ(oldDestructions, 1);
		EXPECT_EQ(newDestructions, 0);
		EXPECT_EQ(pointer.get(), raw);
	}
	EXPECT_EQ(newDestructions, 1);
}

TEST(UniquePtr, ResetWithoutAPointerEmpties)
{
	int destructions = 0;
	silly::UniquePtr<Tracked> first(new Tracked(destructions));
	first.reset();
	EXPECT_EQ(destructions, 1);
	EXPECT_EQ(first.get(), nullptr);

	silly::UniquePtr<Tracked> second(new Tracked(destructions));
	second.reset(nullptr);
	EXPECT_EQ(destructions, 2);
	EXPECT_EQ(second.get(), nullptr);
}

TEST(UniquePtr, ResetStoresTheNewPointerBeforeDeletingTheOld)
{
	WatchesOwner* seen = nullptr;
	silly::UniquePtr<WatchesOwner> pointer;
	pointer.reset(new WatchesOwner(pointer, seen));

	WatchesOwner* replacement = new WatchesOwner(pointer, seen);
	pointer.reset(replacement);
	EXPECT_EQ(seen, replacement);

	pointer.reset();
	EXPECT_EQ(seen, nullptr);
}

TEST(UniquePtr, MemberSwapExchangesOwnership)
{
	int* first = new int(1);
	int* second = new int(2);
	silly::UniquePtr<int> a(first);
	silly::UniquePtr<int> b(second);
	a.swap(b);
	EXPECT_EQ(a.get(), second);
	EXPECT_EQ(b.get(), first);

	silly::UniquePtr<int> empty;
	a.swap(empty);
	EXPECT_EQ(a.get(), nullptr);
	EXPECT_EQ(empty.get(), second);
}

TEST(UniquePtr, NonMemberSwapExchangesOwnership)
{
	int* first = new int(1);
	int* second = new int(2);
	silly::UniquePtr<int> a(first);
	silly::UniquePtr<int> b(second);
	swap(a, b);
	EXPECT_EQ(a.get(), second);
	EXPECT_EQ(b.get(), first);
}

TEST(UniquePtr, VectorReallocationKeepsTheObjects)
{
	int destructions = 0;
	{
		std::vector<silly::UniquePtr<Tracked>> pointers;
		for (int i = 0; i < 100; ++i)
		{
			pointers.emplace_back(new Tracked(destructions, i));
		}
		EXPECT_EQ(destructions, 0);
		for (std::size_t i = 0; i < pointers.size(); ++i)
		{
			EXPECT_EQ(pointers[i]->Value(), static_cast<int>(i));
		}
	}
	EXPECT_EQ(destructions, 100);
}

TEST(UniquePtr, OwnershipTransfersAreNoexcept)
{
	using Pointer = silly::UniquePtr<int>;
	static_assert(std::is_nothrow_move_constructible_v<Pointer>);
	static_assert(std::is_nothrow_move_assignable_v<Pointer>);
	static_assert(std::is_nothrow_assignable_v<Pointer&, std::nullptr_t>);
	static_assert(noexcept(std::declval<Pointer&>().release()));
	static_assert(noexcept(std::declval<Pointer&>().reset()));
	static_assert(noexcept(std::declval<Pointer&>().reset(std::declval<int*>())));
	static_assert(noexcept(std::declval<Pointer&>().swap(std::declval<Pointer&>())));
	static_assert(noexcept(swap(std::declval<Pointer&>(), std::declval<Pointer&>())));
}

TEST(UniquePtr, DefaultDeleteDeletesTheObject)
{
	static_assert(std::is_empty_v<silly::DefaultDelete<Tracked>>);
	static_assert(std::is_nothrow_invocable_v<const silly::DefaultDelete<Tracked>&, Tracked*>);

	int destructions = 0;
	const silly::DefaultDelete<Tracked> deleter{};
	deleter(new Tracked(destructions));
	EXPECT_EQ(destructions, 1);
}

TEST(UniquePtr, DeleterTypeDefaultsToDefaultDelete)
{
	static_assert(std::is_same_v<silly::UniquePtr<int>::deleter_type, silly::DefaultDelete<int>>);
	static_assert(std::is_same_v<silly::UniquePtr<int, LoggingDeleter>::deleter_type, LoggingDeleter>);
}

TEST(UniquePtr, DestructorCallsTheDeleterOnceWithTheOwnedPointer)
{
	DeleteRecord record;
	int* raw = new int(1);
	{
		silly::UniquePtr<int, LoggingDeleter> pointer(raw, LoggingDeleter(record));
		EXPECT_EQ(record.calls, 0);
	}
	EXPECT_EQ(record.calls, 1);
	EXPECT_EQ(record.lastDeleted, raw);
}

TEST(UniquePtr, DestructorSkipsTheDeleterWhenEmpty)
{
	DeleteRecord record;
	{
		silly::UniquePtr<int, LoggingDeleter> pointer(nullptr, LoggingDeleter(record));
	}
	EXPECT_EQ(record.calls, 0);
}

TEST(UniquePtr, ConstructsFromAnLvalueDeleter)
{
	DeleteRecord record;
	const LoggingDeleter deleter(record, 5);
	{
		silly::UniquePtr<int, LoggingDeleter> pointer(new int(1), deleter);
		EXPECT_EQ(pointer.get_deleter().Id(), 5);
	}
	EXPECT_EQ(record.calls, 1);
	EXPECT_EQ(record.lastDeleterId, 5);
}

TEST(UniquePtr, GetDeleterGivesAccessToTheStoredDeleter)
{
	DeleteRecord record;
	silly::UniquePtr<int, LoggingDeleter> pointer(new int(1), LoggingDeleter(record, 7));
	const silly::UniquePtr<int, LoggingDeleter>& constPointer = pointer;
	static_assert(std::is_same_v<decltype(pointer.get_deleter()), LoggingDeleter&>);
	static_assert(std::is_same_v<decltype(constPointer.get_deleter()), const LoggingDeleter&>);

	EXPECT_EQ(pointer.get_deleter().Id(), 7);
	pointer.get_deleter().SetId(8);
	EXPECT_EQ(constPointer.get_deleter().Id(), 8);

	pointer.reset();
	EXPECT_EQ(record.lastDeleterId, 8);
}

TEST(UniquePtr, ResetCallsTheDeleter)
{
	DeleteRecord record;
	int* first = new int(1);
	silly::UniquePtr<int, LoggingDeleter> pointer(first, LoggingDeleter(record));

	pointer.reset(new int(2));
	EXPECT_EQ(record.calls, 1);
	EXPECT_EQ(record.lastDeleted, first);

	pointer.reset();
	EXPECT_EQ(record.calls, 2);

	pointer.reset();
	EXPECT_EQ(record.calls, 2);
}

TEST(UniquePtr, ReleaseDoesNotCallTheDeleter)
{
	DeleteRecord record;
	int* raw = new int(1);
	{
		silly::UniquePtr<int, LoggingDeleter> pointer(raw, LoggingDeleter(record));
		EXPECT_EQ(pointer.release(), raw);
	}
	EXPECT_EQ(record.calls, 0);
	delete raw;
}

TEST(UniquePtr, MoveConstructionCarriesTheDeleter)
{
	DeleteRecord record;
	int* raw = new int(1);
	{
		silly::UniquePtr<int, LoggingDeleter> source(raw, LoggingDeleter(record, 7));
		silly::UniquePtr<int, LoggingDeleter> target(std::move(source));
		EXPECT_EQ(target.get(), raw);
		EXPECT_EQ(target.get_deleter().Id(), 7);
		EXPECT_EQ(record.calls, 0);
	}
	EXPECT_EQ(record.calls, 1);
	EXPECT_EQ(record.lastDeleterId, 7);
}

TEST(UniquePtr, MoveAssignmentUsesTheOldDeleterThenTakesTheNewOne)
{
	DeleteRecord record;
	int* oldRaw = new int(1);
	int* newRaw = new int(2);
	silly::UniquePtr<int, LoggingDeleter> target(oldRaw, LoggingDeleter(record, 1));
	silly::UniquePtr<int, LoggingDeleter> source(newRaw, LoggingDeleter(record, 2));

	target = std::move(source);
	EXPECT_EQ(record.calls, 1);
	EXPECT_EQ(record.lastDeleted, oldRaw);
	EXPECT_EQ(record.lastDeleterId, 1);
	EXPECT_EQ(target.get(), newRaw);
	EXPECT_EQ(target.get_deleter().Id(), 2);
	EXPECT_EQ(source.get(), nullptr);
}

TEST(UniquePtr, MoveOnlyDeleterIsMovedNotCopied)
{
	int calls = 0;
	{
		silly::UniquePtr<int, MoveOnlyDeleter> first(new int(1), MoveOnlyDeleter(calls));
		silly::UniquePtr<int, MoveOnlyDeleter> second(std::move(first));
		first = std::move(second);
		silly::UniquePtr<int, MoveOnlyDeleter> third(new int(2), MoveOnlyDeleter(calls));
		swap(first, third);
		first.reset();
		EXPECT_EQ(calls, 1);
	}
	EXPECT_EQ(calls, 2);
}

TEST(UniquePtr, SwapExchangesTheDeleters)
{
	DeleteRecord record;
	int* first = new int(1);
	int* second = new int(2);
	silly::UniquePtr<int, LoggingDeleter> a(first, LoggingDeleter(record, 1));
	silly::UniquePtr<int, LoggingDeleter> b(second, LoggingDeleter(record, 2));

	a.swap(b);
	EXPECT_EQ(a.get(), second);
	EXPECT_EQ(a.get_deleter().Id(), 2);
	EXPECT_EQ(b.get(), first);
	EXPECT_EQ(b.get_deleter().Id(), 1);

	swap(a, b);
	EXPECT_EQ(a.get(), first);
	EXPECT_EQ(a.get_deleter().Id(), 1);
	EXPECT_EQ(b.get(), second);
	EXPECT_EQ(b.get_deleter().Id(), 2);
}

TEST(UniquePtr, FunctionPointerDeleterIsCalledAndCostsAPointer)
{
	static_assert(sizeof(silly::UniquePtr<int, IntDeleterFunction>) == sizeof(int*) + sizeof(IntDeleterFunction));

	s_functionDeleterCalls = 0;
	{
		silly::UniquePtr<int, IntDeleterFunction> pointer(new int(1), &DeleteInt);
		EXPECT_TRUE(pointer.get_deleter() == &DeleteInt);
	}
	EXPECT_EQ(s_functionDeleterCalls, 1);
}

TEST(UniquePtr, DefaultConstructorsNeedADefaultConstructibleNonPointerDeleter)
{
	using FunctionPointer = silly::UniquePtr<int, IntDeleterFunction>;
	static_assert(!std::is_default_constructible_v<FunctionPointer>);
	static_assert(!std::is_constructible_v<FunctionPointer, std::nullptr_t>);
	static_assert(!std::is_constructible_v<FunctionPointer, int*>);
	static_assert(std::is_constructible_v<FunctionPointer, int*, IntDeleterFunction>);

	using Logging = silly::UniquePtr<int, LoggingDeleter>;
	static_assert(!std::is_default_constructible_v<Logging>);
	static_assert(!std::is_constructible_v<Logging, std::nullptr_t>);
	static_assert(!std::is_constructible_v<Logging, int*>);
	static_assert(std::is_constructible_v<Logging, int*, LoggingDeleter>);
}

TEST(UniquePtr, EmptyStructDeleterCostsNothing)
{
	static_assert(sizeof(silly::UniquePtr<Tracked, TrackedDeleter>) == sizeof(Tracked*));

	int destructions = 0;
	{
		silly::UniquePtr<Tracked, TrackedDeleter> pointer(new Tracked(destructions));
	}
	EXPECT_EQ(destructions, 1);
}

TEST(UniquePtr, StatelessLambdaDeleterCostsNothing)
{
	auto deleter = [](Tracked* ptr) { delete ptr; };
	using Pointer = silly::UniquePtr<Tracked, decltype(deleter)>;
	static_assert(sizeof(Pointer) == sizeof(Tracked*));

	int destructions = 0;
	{
		Pointer pointer(new Tracked(destructions), deleter);
	}
	EXPECT_EQ(destructions, 1);
}

TEST(UniquePtr, DeleterMembersAreNoexcept)
{
	using Pointer = silly::UniquePtr<int, LoggingDeleter>;
	static_assert(std::is_nothrow_constructible_v<Pointer, int*, const LoggingDeleter&>);
	static_assert(std::is_nothrow_constructible_v<Pointer, int*, LoggingDeleter&&>);
	static_assert(noexcept(std::declval<Pointer&>().get_deleter()));
	static_assert(noexcept(std::declval<const Pointer&>().get_deleter()));
}

TEST(UniquePtr, WorksAsAPimplMember)
{
	Widget widget;
	EXPECT_EQ(widget.Value(), 42);
}

TEST(UniquePtr, ArrayDefaultDeleteDeletesEveryElement)
{
	static_assert(std::is_empty_v<silly::DefaultDelete<CountedElement[]>>);
	static_assert(std::is_nothrow_invocable_v<const silly::DefaultDelete<CountedElement[]>&, CountedElement*>);

	s_elementDestructions = 0;
	const silly::DefaultDelete<CountedElement[]> deleter{};
	deleter(new CountedElement[3]);
	EXPECT_EQ(s_elementDestructions, 3);
}

TEST(UniquePtr, ArrayMemberTypes)
{
	static_assert(std::is_same_v<silly::UniquePtr<int[]>::element_type, int>);
	static_assert(std::is_same_v<silly::UniquePtr<int[]>::pointer, int*>);
	static_assert(std::is_same_v<silly::UniquePtr<int[]>::deleter_type, silly::DefaultDelete<int[]>>);
}

TEST(UniquePtr, ArrayDefaultConstructedIsEmpty)
{
	silly::UniquePtr<int[]> pointer;
	EXPECT_EQ(pointer.get(), nullptr);
	EXPECT_FALSE(pointer);

	silly::UniquePtr<int[]> fromNullptr = nullptr;
	EXPECT_EQ(fromNullptr.get(), nullptr);
}

TEST(UniquePtr, ArrayPointerConstructorIsExplicit)
{
	static_assert(std::is_constructible_v<silly::UniquePtr<int[]>, int*>);
	static_assert(!std::is_convertible_v<int*, silly::UniquePtr<int[]>>);

	int* raw = new int[2];
	silly::UniquePtr<int[]> pointer(raw);
	EXPECT_EQ(pointer.get(), raw);
	EXPECT_TRUE(pointer);
}

TEST(UniquePtr, ArrayDestructorDeletesEveryElement)
{
	s_elementDestructions = 0;
	{
		silly::UniquePtr<CountedElement[]> pointer(new CountedElement[4]);
		EXPECT_EQ(s_elementDestructions, 0);
	}
	EXPECT_EQ(s_elementDestructions, 4);
}

TEST(UniquePtr, ArraySubscriptReadsAndWritesElements)
{
	silly::UniquePtr<int[]> pointer(new int[3]{ 1, 2, 3 });
	EXPECT_EQ(pointer[0], 1);
	EXPECT_EQ(pointer[2], 3);
	pointer[1] = 20;
	EXPECT_EQ(pointer[1], 20);
	EXPECT_EQ(pointer.get()[1], 20);
}

TEST(UniquePtr, ArrayConstnessIsShallow)
{
	const silly::UniquePtr<int[]> pointer(new int[2]{ 1, 2 });
	pointer[0] = 10;
	EXPECT_EQ(pointer[0], 10);
	static_assert(std::is_same_v<decltype(pointer[0]), int&>);
	static_assert(std::is_same_v<decltype(pointer.get()), int*>);
}

TEST(UniquePtr, OnlyArraysHaveSubscript)
{
	static_assert(!HasDereference<silly::UniquePtr<int[]>>);
	static_assert(!HasArrow<silly::UniquePtr<int[]>>);
	static_assert(HasSubscript<silly::UniquePtr<int[]>>);

	static_assert(HasDereference<silly::UniquePtr<int>>);
	static_assert(HasArrow<silly::UniquePtr<int>>);
	static_assert(!HasSubscript<silly::UniquePtr<int>>);
}

TEST(UniquePtr, ArrayRejectsPointersToDerived)
{
	using Array = silly::UniquePtr<Base[]>;
	using ArrayDeleter = silly::DefaultDelete<Base[]>;
	static_assert(std::is_constructible_v<Array, Base*>);
	static_assert(std::is_constructible_v<Array, std::nullptr_t>);
	static_assert(!std::is_constructible_v<Array, Derived*>);
	static_assert(std::is_constructible_v<Array, Base*, ArrayDeleter>);
	static_assert(std::is_constructible_v<Array, std::nullptr_t, ArrayDeleter>);
	static_assert(!std::is_constructible_v<Array, Derived*, ArrayDeleter>);
	static_assert(!std::is_constructible_v<Array, Derived*, const ArrayDeleter&>);
	static_assert(CanResetFrom<Array, Base*>);
	static_assert(CanResetFrom<Array, std::nullptr_t>);
	static_assert(!CanResetFrom<Array, Derived*>);

	static_assert(std::is_constructible_v<silly::UniquePtr<Base>, Derived*>);
	static_assert(CanResetFrom<silly::UniquePtr<Base>, Derived*>);
}

TEST(UniquePtr, ArrayMoveConstructorTransfersOwnership)
{
	s_elementDestructions = 0;
	CountedElement* raw = new CountedElement[2];
	{
		silly::UniquePtr<CountedElement[]> source(raw);
		silly::UniquePtr<CountedElement[]> target(std::move(source));
		EXPECT_EQ(target.get(), raw);
		EXPECT_EQ(source.get(), nullptr);
		EXPECT_EQ(s_elementDestructions, 0);
	}
	EXPECT_EQ(s_elementDestructions, 2);
}

TEST(UniquePtr, ArrayMoveAssignmentDeletesTheOldArray)
{
	s_elementDestructions = 0;
	CountedElement* raw = new CountedElement[2];
	silly::UniquePtr<CountedElement[]> target(new CountedElement[3]);
	silly::UniquePtr<CountedElement[]> source(raw);

	target = std::move(source);
	EXPECT_EQ(s_elementDestructions, 3);
	EXPECT_EQ(target.get(), raw);
	EXPECT_EQ(source.get(), nullptr);

	silly::UniquePtr<CountedElement[]>& alias = target;
	target = std::move(alias);
	EXPECT_EQ(target.get(), raw);
	EXPECT_EQ(s_elementDestructions, 3);
}

TEST(UniquePtr, ArrayAssigningNullptrDeletesTheArray)
{
	s_elementDestructions = 0;
	silly::UniquePtr<CountedElement[]> pointer(new CountedElement[2]);
	static_assert(std::is_same_v<decltype(pointer = nullptr), silly::UniquePtr<CountedElement[]>&>);
	EXPECT_EQ(&(pointer = nullptr), &pointer);
	EXPECT_EQ(s_elementDestructions, 2);
	EXPECT_EQ(pointer.get(), nullptr);
}

TEST(UniquePtr, ArrayReleaseGivesUpOwnership)
{
	s_elementDestructions = 0;
	CountedElement* raw = new CountedElement[2];
	{
		silly::UniquePtr<CountedElement[]> pointer(raw);
		EXPECT_EQ(pointer.release(), raw);
		EXPECT_EQ(pointer.get(), nullptr);
	}
	EXPECT_EQ(s_elementDestructions, 0);
	delete[] raw;
	EXPECT_EQ(s_elementDestructions, 2);
}

TEST(UniquePtr, ArrayResetDeletesTheOldArray)
{
	s_elementDestructions = 0;
	CountedElement* replacement = new CountedElement[3];
	silly::UniquePtr<CountedElement[]> pointer(new CountedElement[2]);

	pointer.reset(replacement);
	EXPECT_EQ(s_elementDestructions, 2);
	EXPECT_EQ(pointer.get(), replacement);

	pointer.reset();
	EXPECT_EQ(s_elementDestructions, 5);
	EXPECT_EQ(pointer.get(), nullptr);

	pointer.reset(new CountedElement[1]);
	pointer.reset(nullptr);
	EXPECT_EQ(s_elementDestructions, 6);
	EXPECT_EQ(pointer.get(), nullptr);
}

TEST(UniquePtr, ArraySwapExchangesOwnership)
{
	int* first = new int[1];
	int* second = new int[2];
	silly::UniquePtr<int[]> a(first);
	silly::UniquePtr<int[]> b(second);

	a.swap(b);
	EXPECT_EQ(a.get(), second);
	EXPECT_EQ(b.get(), first);

	swap(a, b);
	EXPECT_EQ(a.get(), first);
	EXPECT_EQ(b.get(), second);
}

TEST(UniquePtr, ArrayUsesACustomDeleter)
{
	DeleteRecord record;
	int* first = new int[2];
	int* second = new int[3];
	{
		silly::UniquePtr<int[], ArrayLoggingDeleter> pointer(first, ArrayLoggingDeleter(record, 1));
		EXPECT_EQ(pointer.get_deleter().Id(), 1);

		pointer.reset(second);
		EXPECT_EQ(record.calls, 1);
		EXPECT_EQ(record.lastDeleted, first);

		silly::UniquePtr<int[], ArrayLoggingDeleter> target(nullptr, ArrayLoggingDeleter(record, 2));
		target = std::move(pointer);
		EXPECT_EQ(record.calls, 1);
		EXPECT_EQ(target.get(), second);
		EXPECT_EQ(target.get_deleter().Id(), 1);
	}
	EXPECT_EQ(record.calls, 2);
	EXPECT_EQ(record.lastDeleted, second);
	EXPECT_EQ(record.lastDeleterId, 1);
}

TEST(UniquePtr, ArrayDefaultConstructorsNeedADefaultConstructibleNonPointerDeleter)
{
	using Logging = silly::UniquePtr<int[], ArrayLoggingDeleter>;
	static_assert(!std::is_default_constructible_v<Logging>);
	static_assert(!std::is_constructible_v<Logging, std::nullptr_t>);
	static_assert(!std::is_constructible_v<Logging, int*>);
	static_assert(std::is_constructible_v<Logging, int*, ArrayLoggingDeleter>);

	using FunctionPointer = silly::UniquePtr<int[], IntDeleterFunction>;
	static_assert(!std::is_default_constructible_v<FunctionPointer>);
	static_assert(!std::is_constructible_v<FunctionPointer, int*>);
}

TEST(UniquePtr, ArrayIsNotCopyable)
{
	static_assert(!std::is_copy_constructible_v<silly::UniquePtr<int[]>>);
	static_assert(!std::is_copy_assignable_v<silly::UniquePtr<int[]>>);
}

TEST(UniquePtr, ArrayIsTheSizeOfARawPointer)
{
	static_assert(sizeof(silly::UniquePtr<int[]>) == sizeof(int*));
}

TEST(UniquePtr, ArrayMembersAreNoexcept)
{
	using Array = silly::UniquePtr<int[]>;
	using ArrayDeleter = silly::DefaultDelete<int[]>;
	static_assert(std::is_nothrow_default_constructible_v<Array>);
	static_assert(std::is_nothrow_constructible_v<Array, std::nullptr_t>);
	static_assert(std::is_nothrow_constructible_v<Array, int*>);
	static_assert(std::is_nothrow_constructible_v<Array, int*, const ArrayDeleter&>);
	static_assert(std::is_nothrow_constructible_v<Array, int*, ArrayDeleter&&>);
	static_assert(std::is_nothrow_destructible_v<Array>);
	static_assert(std::is_nothrow_move_constructible_v<Array>);
	static_assert(std::is_nothrow_move_assignable_v<Array>);
	static_assert(std::is_nothrow_assignable_v<Array&, std::nullptr_t>);
	static_assert(noexcept(std::declval<const Array&>().get()));
	static_assert(noexcept(std::declval<Array&>().get_deleter()));
	static_assert(noexcept(std::declval<const Array&>().get_deleter()));
	static_assert(noexcept(std::declval<const Array&>()[0]));
	static_assert(noexcept(static_cast<bool>(std::declval<const Array&>())));
	static_assert(noexcept(std::declval<Array&>().release()));
	static_assert(noexcept(std::declval<Array&>().reset()));
	static_assert(noexcept(std::declval<Array&>().reset(std::declval<int*>())));
	static_assert(noexcept(std::declval<Array&>().swap(std::declval<Array&>())));
	static_assert(noexcept(swap(std::declval<Array&>(), std::declval<Array&>())));
}

TEST(UniquePtr, MakeUniqueReturnsAUniquePtr)
{
	static_assert(std::is_same_v<decltype(silly::make_unique<int>(1)), silly::UniquePtr<int>>);
	static_assert(std::is_same_v<decltype(silly::make_unique<int[]>(3)), silly::UniquePtr<int[]>>);

	auto pointer = silly::make_unique<int>(42);
	EXPECT_EQ(*pointer, 42);
}

TEST(UniquePtr, MakeUniqueForwardsLvaluesAsLvalues)
{
	std::string text = "hello";
	auto probe = silly::make_unique<ValueCategoryProbe>(text);
	EXPECT_FALSE(probe->FromRvalue());
	EXPECT_EQ(probe->Text(), "hello");
	EXPECT_EQ(text, "hello");
}

TEST(UniquePtr, MakeUniqueForwardsRvaluesAsRvalues)
{
	std::string text = "hello";
	auto probe = silly::make_unique<ValueCategoryProbe>(std::move(text));
	EXPECT_TRUE(probe->FromRvalue());
	EXPECT_EQ(probe->Text(), "hello");
}

TEST(UniquePtr, MakeUniqueForwardsSeveralArguments)
{
	int target = 0;
	auto holder = silly::make_unique<BindsReference>(target, 2, 3);
	EXPECT_EQ(holder->Target(), &target);
	EXPECT_EQ(holder->Sum(), 5);
}

TEST(UniquePtr, MakeUniqueAcceptsMoveOnlyArguments)
{
	int* raw = new int(4);
	silly::UniquePtr<int> inner(raw);
	auto outer = silly::make_unique<silly::UniquePtr<int>>(std::move(inner));
	EXPECT_EQ(outer->get(), raw);
	EXPECT_EQ(inner.get(), nullptr);
}

TEST(UniquePtr, MakeUniqueUsesParenthesesNotBraces)
{
	auto numbers = silly::make_unique<std::vector<int>>(std::size_t{ 3 }, 7);
	EXPECT_EQ(numbers->size(), std::size_t{ 3 });
	EXPECT_EQ((*numbers)[0], 7);
}

TEST(UniquePtr, MakeUniqueValueInitializes)
{
	auto single = silly::make_unique<int>();
	EXPECT_EQ(*single, 0);

	auto elements = silly::make_unique<int[]>(5);
	for (std::size_t i = 0; i < 5; ++i)
	{
		EXPECT_EQ(elements[i], 0);
	}
}

TEST(UniquePtr, MakeUniqueArrayConstructsExactlyCountElements)
{
	s_elementConstructions = 0;
	s_elementDestructions = 0;
	{
		auto elements = silly::make_unique<CountedElement[]>(4);
		EXPECT_EQ(s_elementConstructions, 4);
		EXPECT_EQ(s_elementDestructions, 0);
	}
	EXPECT_EQ(s_elementDestructions, 4);
}

TEST(UniquePtr, MakeUniqueRejectsBoundedArrays)
{
	static_assert(CanMakeUnique<int>);
	static_assert(CanMakeUnique<int, int>);
	static_assert(CanMakeUnique<int[], std::size_t>);
	static_assert(!CanMakeUnique<int[]>);
	static_assert(!CanMakeUnique<int[3]>);
	static_assert(!CanMakeUnique<int[3], std::size_t>);
}

TEST(UniquePtr, MakeUniqueLetsExceptionsThrough)
{
	volatile bool runtimeTrue = true;
	const bool shouldThrow = runtimeTrue;
	EXPECT_THROW(static_cast<void>(silly::make_unique<ThrowsOnRequest>(shouldThrow)), std::runtime_error);
	EXPECT_NO_THROW(static_cast<void>(silly::make_unique<ThrowsOnRequest>(false)));
}

TEST(UniquePtr, DefaultDeleteConvertsFromDerivedToBase)
{
	static_assert(std::is_convertible_v<silly::DefaultDelete<Derived>, silly::DefaultDelete<Base>>);
	static_assert(!std::is_convertible_v<silly::DefaultDelete<Base>, silly::DefaultDelete<Derived>>);
	static_assert(std::is_nothrow_constructible_v<silly::DefaultDelete<Base>, const silly::DefaultDelete<Derived>&>);
	static_assert(std::is_nothrow_default_constructible_v<silly::DefaultDelete<Base>>);
}

TEST(UniquePtr, ConvertsFromDerivedImplicitly)
{
	static_assert(std::is_convertible_v<silly::UniquePtr<Derived>, silly::UniquePtr<Base>>);

	s_derivedDestructions = 0;
	Derived* raw = new Derived;
	{
		silly::UniquePtr<Derived> derived(raw);
		silly::UniquePtr<Base> base = std::move(derived);
		EXPECT_EQ(base.get(), raw);
		EXPECT_EQ(derived.get(), nullptr);
		EXPECT_EQ(s_derivedDestructions, 0);
	}
	EXPECT_EQ(s_derivedDestructions, 1);

	{
		silly::UniquePtr<Base> base = silly::make_unique<Derived>();
		EXPECT_EQ(s_derivedDestructions, 1);
	}
	EXPECT_EQ(s_derivedDestructions, 2);
}

TEST(UniquePtr, ConvertingMoveAssignmentDestroysTheOldObject)
{
	s_derivedDestructions = 0;
	Derived* first = new Derived;
	Derived* second = new Derived;
	silly::UniquePtr<Base> base(first);
	silly::UniquePtr<Derived> derived(second);
	static_assert(std::is_same_v<decltype(base = std::move(derived)), silly::UniquePtr<Base>&>);

	EXPECT_EQ(&(base = std::move(derived)), &base);
	EXPECT_EQ(s_derivedDestructions, 1);
	EXPECT_EQ(base.get(), second);
	EXPECT_EQ(derived.get(), nullptr);
}

TEST(UniquePtr, ConvertingMoveCarriesTheDeleter)
{
	s_derivedDestructions = 0;
	{
		silly::UniquePtr<Derived, BaseDeleter> derived(new Derived, BaseDeleter(7));
		silly::UniquePtr<Base, BaseDeleter> base(std::move(derived));
		EXPECT_EQ(base.get_deleter().Id(), 7);

		silly::UniquePtr<Derived, BaseDeleter> another(new Derived, BaseDeleter(8));
		base = std::move(another);
		EXPECT_EQ(s_derivedDestructions, 1);
		EXPECT_EQ(base.get_deleter().Id(), 8);
	}
	EXPECT_EQ(s_derivedDestructions, 2);
}

TEST(UniquePtr, ConvertingMoveRejectsBadConversions)
{
	static_assert(!std::is_constructible_v<silly::UniquePtr<Derived>, silly::UniquePtr<Base>&&>);
	static_assert(!std::is_assignable_v<silly::UniquePtr<Derived>&, silly::UniquePtr<Base>&&>);

	static_assert(!std::is_constructible_v<silly::UniquePtr<Base>, silly::UniquePtr<Derived>&>);
	static_assert(!std::is_assignable_v<silly::UniquePtr<Base>&, silly::UniquePtr<Derived>&>);

	static_assert(!std::is_constructible_v<silly::UniquePtr<int>, silly::UniquePtr<int[]>&&>);
	static_assert(!std::is_assignable_v<silly::UniquePtr<int>&, silly::UniquePtr<int[]>&&>);
	static_assert(!std::is_constructible_v<silly::UniquePtr<Base[]>, silly::UniquePtr<Derived[]>&&>);

	static_assert(!std::is_constructible_v<silly::UniquePtr<int, LoggingDeleter>, silly::UniquePtr<int>&&>);
	static_assert(!std::is_constructible_v<silly::UniquePtr<int>, silly::UniquePtr<int, LoggingDeleter>&&>);
	static_assert(!std::is_assignable_v<silly::UniquePtr<int>&, silly::UniquePtr<int, LoggingDeleter>&&>);
}

TEST(UniquePtr, ConvertingMoveIsNoexcept)
{
	static_assert(std::is_nothrow_constructible_v<silly::UniquePtr<Base>, silly::UniquePtr<Derived>&&>);
	static_assert(std::is_nothrow_assignable_v<silly::UniquePtr<Base>&, silly::UniquePtr<Derived>&&>);
}

TEST(UniquePtr, ComparesWithNullptr)
{
	silly::UniquePtr<int> empty;
	silly::UniquePtr<int> full(new int(1));
	EXPECT_TRUE(empty == nullptr);
	EXPECT_TRUE(nullptr == empty);
	EXPECT_FALSE(empty != nullptr);
	EXPECT_FALSE(nullptr != empty);
	EXPECT_FALSE(full == nullptr);
	EXPECT_FALSE(nullptr == full);
	EXPECT_TRUE(full != nullptr);
	EXPECT_TRUE(nullptr != full);

	silly::UniquePtr<int[]> emptyArray;
	silly::UniquePtr<int[]> fullArray(new int[2]);
	EXPECT_TRUE(emptyArray == nullptr);
	EXPECT_TRUE(nullptr == emptyArray);
	EXPECT_TRUE(fullArray != nullptr);
	EXPECT_TRUE(nullptr != fullArray);
}

TEST(UniquePtr, ComparesTwoPointersByAddress)
{
	int values[2] = { 1, 2 };
	silly::UniquePtr<int, NoOpDeleter> first(&values[0]);
	silly::UniquePtr<int, NoOpDeleter> second(&values[1]);
	silly::UniquePtr<int, NoOpDeleter> alsoFirst(&values[0]);
	static_assert(std::is_same_v<decltype(first <=> second), std::strong_ordering>);

	EXPECT_TRUE(first == alsoFirst);
	EXPECT_FALSE(first != alsoFirst);
	EXPECT_FALSE(first == second);
	EXPECT_TRUE(first != second);

	EXPECT_TRUE(first < second);
	EXPECT_TRUE(first <= second);
	EXPECT_FALSE(first > second);
	EXPECT_FALSE(first >= second);
	EXPECT_TRUE((first <=> second) < 0);
	EXPECT_TRUE((second <=> first) > 0);
	EXPECT_TRUE((first <=> alsoFirst) == 0);
}

TEST(UniquePtr, ComparesAcrossTypesAndDeleters)
{
	Derived objects[2];
	silly::UniquePtr<Derived, NoOpDeleter> derived(&objects[0]);
	silly::UniquePtr<Base, NoOpDeleter> sameBase(&objects[0]);
	silly::UniquePtr<Base, NoOpDeleter> laterBase(&objects[1]);

	EXPECT_TRUE(sameBase == derived);
	EXPECT_TRUE(derived == sameBase);
	EXPECT_TRUE((sameBase <=> derived) == 0);
	EXPECT_TRUE(derived < laterBase);
	EXPECT_TRUE((laterBase <=> derived) > 0);

	silly::UniquePtr<Derived> owning(new Derived);
	EXPECT_FALSE(owning == derived);
	EXPECT_TRUE(owning != derived);
}

TEST(UniquePtr, ArraysCompareByAddress)
{
	int values[4] = {};
	silly::UniquePtr<int[], NoOpDeleter> front(values);
	silly::UniquePtr<int[], NoOpDeleter> back(values + 2);
	silly::UniquePtr<int[], NoOpDeleter> alsoFront(values);

	EXPECT_TRUE(front == alsoFront);
	EXPECT_TRUE(front != back);
	EXPECT_TRUE(front < back);
	EXPECT_TRUE((back <=> front) > 0);
}

#ifndef NDEBUG

TEST(UniquePtr, DereferencingAnEmptyPointerAssertsInDebug)
{
	silly::UniquePtr<int> pointer;
	EXPECT_EXIT(static_cast<void>(*pointer), ::testing::ExitedWithCode(3), "");
}

TEST(UniquePtr, ArrowOnAnEmptyPointerAssertsInDebug)
{
	silly::UniquePtr<int> pointer;
	EXPECT_EXIT(static_cast<void>(pointer.operator->()), ::testing::ExitedWithCode(3), "");
}

TEST(UniquePtr, ArraySubscriptOnAnEmptyPointerAssertsInDebug)
{
	silly::UniquePtr<int[]> pointer;
	EXPECT_EXIT(static_cast<void>(pointer[0]), ::testing::ExitedWithCode(3), "");
}

#endif // !NDEBUG
