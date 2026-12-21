#pragma once

#include <RealityCore/Assert/Assert.h>

#include <concepts>
#include <cstddef>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

namespace reality::core
{

// Move-only void() callable stored inline, without heap allocations.
// Unlike std::function, it accepts move-only captures such as std::unique_ptr.
//
// Ownership: owns the callable and its captures, destroyed with it.
// Threads: not synchronized. ThreadPool invokes and destroys it on the thread that runs the task.
class TaskFunction
{
public:
    // Capture a pointer to the data when it does not fit.
    static constexpr std::size_t kCapacity = 64;

    TaskFunction() noexcept = default;

    template <class F>
        requires(!std::same_as<std::remove_cvref_t<F>, TaskFunction> && std::invocable<std::decay_t<F>&>)
    TaskFunction(F&& function) // Implicit on purpose, so that a lambda can be passed directly.
        : m_operations(GetOperations<std::decay_t<F>>())
    {
        using Callable = std::decay_t<F>;
        static_assert(sizeof(Callable) <= kCapacity, "The captures do not fit in a TaskFunction");
        static_assert(alignof(Callable) <= alignof(std::max_align_t));
        static_assert(std::is_nothrow_move_constructible_v<Callable>);
        ::new (static_cast<void*>(m_storage)) Callable(std::forward<F>(function));
    }

    TaskFunction(TaskFunction&& other) noexcept { MoveFrom(other); }

    TaskFunction& operator=(TaskFunction&& other) noexcept
    {
        if (this != &other)
        {
            Reset();
            MoveFrom(other);
        }
        return *this;
    }

    TaskFunction(const TaskFunction&) = delete;
    TaskFunction& operator=(const TaskFunction&) = delete;

    ~TaskFunction() { Reset(); }

    explicit operator bool() const noexcept { return m_operations != nullptr; }

    // Must not be empty.
    void operator()()
    {
        REALITY_ASSERT(m_operations != nullptr);
        m_operations->m_invoke(m_storage);
    }

private:
    struct Operations
    {
        void (*m_invoke)(void* callable);
        void (*m_relocate)(void* from, void* to) noexcept; // Leaves from destroyed.
        void (*m_destroy)(void* callable) noexcept;
    };

    template <class Callable>
    static void Invoke(void* callable)
    {
        static_cast<void>((*std::launder(static_cast<Callable*>(callable)))());
    }

    template <class Callable>
    static void Relocate(void* from, void* to) noexcept
    {
        Callable* const source = std::launder(static_cast<Callable*>(from));
        ::new (to) Callable(std::move(*source));
        std::destroy_at(source);
    }

    template <class Callable>
    static void Destroy(void* callable) noexcept
    {
        std::destroy_at(std::launder(static_cast<Callable*>(callable)));
    }

    // A function local: MSVC reports C4268 for the equivalent static member template.
    template <class Callable>
    static const Operations* GetOperations() noexcept
    {
        static constexpr Operations operations{&Invoke<Callable>, &Relocate<Callable>, &Destroy<Callable>};
        return &operations;
    }

    void MoveFrom(TaskFunction& other) noexcept
    {
        if (other.m_operations != nullptr)
        {
            other.m_operations->m_relocate(other.m_storage, m_storage);
            m_operations = std::exchange(other.m_operations, nullptr);
        }
    }

    void Reset() noexcept
    {
        if (m_operations != nullptr)
        {
            std::exchange(m_operations, nullptr)->m_destroy(m_storage);
        }
    }

    alignas(std::max_align_t) std::byte m_storage[kCapacity];
    const Operations* m_operations = nullptr;
};

} // namespace reality::core
