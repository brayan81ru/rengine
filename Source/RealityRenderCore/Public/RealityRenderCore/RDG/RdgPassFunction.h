#pragma once

#include <RealityCore/Assert/Assert.h>

#include <concepts>
#include <cstddef>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

namespace reality::rendercore
{

class RdgPassContext;

// Move-only void(const RdgPassContext&) callable stored inline, so declaring passes allocates nothing. Same
// technique as core::TaskFunction, with an argument.
//
// It is called as const: recording a pass must not change its captures.
// Ownership: owns the callable and its captures, destroyed by RenderGraph::Reset.
// Threads: not synchronized. Called on the thread that executes the graph.
class RdgPassFunction
{
public:
    // Room for some ids and pointers. Capture a pointer to the data when it does not fit.
    static constexpr std::size_t kCapacity = 128;

    RdgPassFunction() noexcept = default;

    template <class F>
        requires(!std::same_as<std::remove_cvref_t<F>, RdgPassFunction> &&
                 std::invocable<const std::decay_t<F>&, const RdgPassContext&>)
    explicit RdgPassFunction(F&& function)
        : m_operations(GetOperations<std::decay_t<F>>())
    {
        using Callable = std::decay_t<F>;
        static_assert(sizeof(Callable) <= kCapacity, "The captures do not fit in a RdgPassFunction");
        static_assert(alignof(Callable) <= alignof(std::max_align_t));
        static_assert(std::is_nothrow_move_constructible_v<Callable>);
        ::new (static_cast<void*>(m_storage)) Callable(std::forward<F>(function));
    }

    RdgPassFunction(RdgPassFunction&& other) noexcept { MoveFrom(other); }

    RdgPassFunction& operator=(RdgPassFunction&& other) noexcept
    {
        if (this != &other)
        {
            Clear();
            MoveFrom(other);
        }
        return *this;
    }

    RdgPassFunction(const RdgPassFunction&) = delete;
    RdgPassFunction& operator=(const RdgPassFunction&) = delete;

    ~RdgPassFunction() { Clear(); }

    explicit operator bool() const noexcept { return m_operations != nullptr; }

    // Must not be empty.
    void operator()(const RdgPassContext& context) const
    {
        REALITY_ASSERT(m_operations != nullptr);
        m_operations->m_invoke(m_storage, context);
    }

private:
    struct Operations
    {
        void (*m_invoke)(const void* callable, const RdgPassContext& context);
        void (*m_relocate)(void* from, void* to) noexcept; // Leaves from destroyed.
        void (*m_destroy)(void* callable) noexcept;
    };

    template <class Callable>
    static void Invoke(const void* callable, const RdgPassContext& context)
    {
        static_cast<void>((*std::launder(static_cast<const Callable*>(callable)))(context));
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

    void MoveFrom(RdgPassFunction& other) noexcept
    {
        if (other.m_operations != nullptr)
        {
            other.m_operations->m_relocate(other.m_storage, m_storage);
            m_operations = std::exchange(other.m_operations, nullptr);
        }
    }

    void Clear() noexcept
    {
        if (m_operations != nullptr)
        {
            std::exchange(m_operations, nullptr)->m_destroy(m_storage);
        }
    }

    alignas(std::max_align_t) std::byte m_storage[kCapacity];
    const Operations* m_operations = nullptr;
};

} // namespace reality::rendercore
