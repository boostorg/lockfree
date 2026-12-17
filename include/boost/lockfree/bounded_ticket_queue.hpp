//  lock-free bounded ticket queue
//  based on Dmitry Vyukov's bounded MPMC queue algorithm
//  (the "Dyukov turnstile"): each cell carries a monotonically
//  increasing ticket that gates producer and consumer access.
//
//  Copyright (C) 2026 Tim Blechmann
//
//  Distributed under the Boost Software License, Version 1.0. (See
//  accompanying file LICENSE_1_0.txt or copy at
//  http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_LOCKFREE_BOUNDED_TICKET_QUEUE_HPP_INCLUDED
#define BOOST_LOCKFREE_BOUNDED_TICKET_QUEUE_HPP_INCLUDED

#include <boost/config.hpp>
#ifdef BOOST_HAS_PRAGMA_ONCE
#    pragma once
#endif

#include <boost/assert.hpp>
#include <boost/core/allocator_access.hpp>
#include <boost/core/span.hpp>
#include <boost/parameter/optional.hpp>
#include <boost/parameter/parameters.hpp>

#include <boost/lockfree/detail/atomic.hpp>
#include <boost/lockfree/detail/copy_payload.hpp>
#include <boost/lockfree/detail/parameter.hpp>
#include <boost/lockfree/detail/power_of_two.hpp>
#include <boost/lockfree/detail/prefix.hpp>
#include <boost/lockfree/detail/uses_optional.hpp>
#include <boost/lockfree/lockfree_forward.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

#if defined( _MSC_VER )
#    pragma warning( push )
#    pragma warning( disable : 4324 )
#endif


namespace boost { namespace lockfree {

#ifndef BOOST_DOXYGEN_INVOKED
namespace detail {

typedef parameter::parameters< boost::parameter::optional< tag::allocator >,
                               boost::parameter::optional< tag::capacity >,
                               boost::parameter::optional< tag::single_producer >,
                               boost::parameter::optional< tag::single_consumer > >
    bounded_ticket_queue_signature;

} /* namespace detail */
#endif

struct allow_spurious_failure_t
{};

#ifdef BOOST_NO_CXX17_INLINE_VARIABLES
static
#else
inline
#endif
    constexpr allow_spurious_failure_t allow_spurious_failure;

/** Bounded ticket queue based on Dmitry Vyukov's bounded MPMC
 *  queue (the "Dyukov turnstile")
 *  (<a href="https://www.1024cores.net/home/lock-free-algorithms/queues/bounded-mpmc-queue">reference</a>).
 *
 *  The queue uses a fixed-size ring buffer of cells, each
 *  protected by a monotonically increasing ticket (sequence
 *  number).  Producers and consumers coordinate solely by
 *  advancing this ticket.
 *
 *  Operations are linearizable unless `allow_spurious_failure`
 *  is passed: push returns false only when the queue is full, and
 *  pop/consume_one only when it is empty.  An operation without
 *  `allow_spurious_failure` may however block waiting for an
 *  in-progress opposite-side operation to finish.
 *
 *  \section bounded_ticket_queue_caveats Caveats
 *  Passing `allow_spurious_failure` as first argument to a single
 *  operation opts that operation out of waiting (bounded-attempt
 *  behavior: it returns without waiting for a specific in-progress
 *  operation): it may then return false even though the queue is
 *  not full/empty, as described below.  The token forms are only
 *  viable where spurious failure is possible - push with multiple
 *  consumers, pop/consume_one with multiple producers.  In all
 *  other configurations operations without `allow_spurious_failure`
 *  are already linearizable and the token forms are unavailable.
 *
 *  - **Multiple producers.** Without `allow_spurious_failure`,
 *    pop waits for an in-progress push to finish constructing its
 *    element instead of failing spuriously, so a producer suspended
 *    during element construction can block pop indefinitely.  With
 *    `allow_spurious_failure`, pop may return false even though the
 *    queue is not empty, including when a push has already completed
 *    and no element has been removed since; callers that cannot
 *    tolerate a spurious failure must use the form without
 *    `allow_spurious_failure` or retry pop after a token failure.
 *  - **Multiple consumers.** Without `allow_spurious_failure`,
 *    push waits for an in-progress pop to finish instead of failing
 *    spuriously, so a consumer suspended during pop can block push
 *    indefinitely.  With `allow_spurious_failure`, push may return
 *    false even though the queue is not full, including when a pop
 *    has already completed and no element has been added since;
 *    callers that cannot tolerate a spurious failure must use the
 *    form without `allow_spurious_failure` or retry push after a
 *    token failure.
 *  - **Blocking.** Operations without `allow_spurious_failure`
 *    may wait for user code in a concurrent operation (element
 *    construction or the `consume_one` functor) to complete.  Such
 *    code must not wait for progress of the opposite-side operation
 *    on the same queue: the queue can deadlock.  With multiple
 *    producers or consumers, operations without
 *    `allow_spurious_failure` are therefore not wait-free.
 *  - **Ordering and fairness.** When pushes overlap, their
 *    elements may be delivered in a different order than the
 *    pushes complete.  There is no fairness guarantee: a thread
 *    may be overtaken by others repeatedly.
 *
 *  \par Policies
 *  - \ref boost::lockfree::capacity (optional):\n
 *    Sets the queue capacity at compile time. Implies a static
 *    storage buffer and precludes specifying an allocator.
 *  - \ref boost::lockfree::allocator (default \c std::allocator<void>).\n
 *    Allocator used for the cell storage. Only valid when the
 *    capacity is specified at run time.
 *  - \ref boost::lockfree::single_producer (default \c false):\n
 *    If true, only one thread may call push.  Without
 *    `allow_spurious_failure`, push returns false only if the
 *    queue is full, but may block with multiple consumers waiting
 *    for an in-progress pop to finish; push with
 *    `allow_spurious_failure` never waits for a specific pop and
 *    may return false spuriously.  Prefer this configuration when
 *    pop must never block on an in-progress push.
 *  - \ref boost::lockfree::single_consumer (default \c false):\n
 *    If true, only one thread may call pop.  Without
 *    `allow_spurious_failure`, pop returns false only if the
 *    queue is empty, but may block with multiple producers waiting
 *    for an in-progress push to finish; pop with
 *    `allow_spurious_failure` never waits for a specific push and
 *    may return false spuriously.  Prefer this configuration when
 *    push must never block on an in-progress pop.
 *
 *  \par Requirements
 *  - T must be copy- or move-constructible, depending on which
 *    \c push overload is used.
 *  - T must be move-constructible and move-assignable.
 */
template < typename T, typename... Options >
class bounded_ticket_queue
{
private:
#ifndef BOOST_DOXYGEN_INVOKED

    typedef typename detail::bounded_ticket_queue_signature::bind< Options... >::type bound_args;

    static constexpr bool   has_capacity          = detail::extract_capacity< bound_args >::has_capacity;
    static constexpr size_t compile_time_capacity = detail::extract_capacity< bound_args >::capacity;

    static constexpr bool is_single_producer = detail::extract_single_producer< bound_args >::value;
    static constexpr bool is_single_consumer = detail::extract_single_consumer< bound_args >::value;

    // Spurious failure is only possible for push with multiple consumers
    // (a consumer may have completed a pop of a later element while an
    // earlier consumer has not released its cell yet) and for pop /
    // consume_one with multiple producers (a producer may have
    // completed a push of a later element while an earlier producer has
    // not published its cell yet).  The allow_spurious_failure overloads
    // are viable exactly in the configurations listed here.
    static constexpr bool push_can_fail_spuriously = !is_single_consumer;
    static constexpr bool pop_can_fail_spuriously  = !is_single_producer;

    struct cell
    {
        detail::atomic< size_t > sequence;
        alignas( T ) std::array< unsigned char, sizeof( T ) > storage_buffer;

        template < typename U >
        void construct_from( U&& v, size_t pos )
        {
            ::new ( storage_buffer.data() ) T( std::forward< U >( v ) );
            sequence.store( pos, detail::memory_order_release );
        }

        T take()
        {
            struct destroy_on_exit
            {
                cell& c;
                ~destroy_on_exit()
                {
                    reinterpret_cast< T* >( c.storage_buffer.data() )->~T();
                }
            } guard { *this };

            T* ptr = reinterpret_cast< T* >( storage_buffer.data() );

            return std::move( *ptr );
        }
    };

    // ---- allocator ----

    typedef detail::extract_allocator_t< bound_args, cell > cell_allocator;

    static constexpr bool has_allocator_arg = detail::extract_allocator< bound_args, cell >::has_allocator;

    static_assert( !( has_capacity && has_allocator_arg ),
                   "bounded_ticket_queue: capacity and allocator are mutually exclusive" );

    // ---- storage policies ----

    struct alignas( detail::cacheline_bytes ) compile_time_storage
    {
        compile_time_storage()
        {
            for ( cell& c : buffer_ )
                c.sequence.store( &c - buffer_.data(), detail::memory_order_relaxed );
        }

        static constexpr size_t buffer_capacity_ = compile_time_capacity;
        static constexpr size_t buffer_mask_     = compile_time_capacity - 1;
        static constexpr bool   is_pow2_         = detail::is_power_of_two( compile_time_capacity );

        std::array< cell, compile_time_capacity > buffer_ {};

        cell& get_cell( size_t pos )
        {
            size_t index = is_pow2_ ? ( pos & buffer_mask_ ) : ( pos % buffer_capacity_ );
            return buffer_[ index ];
        }

        bool is_lock_free() const
        {
            return std::all_of( buffer_.begin(), buffer_.end(), []( const cell& c ) {
                return c.sequence.is_lock_free();
            } );
        }
    };

    struct alignas( detail::cacheline_bytes ) runtime_storage : private cell_allocator
    {
        runtime_storage() = default;

        runtime_storage( size_t n, cell_allocator const& alloc = {} ) :
            cell_allocator( alloc ),
            buffer_capacity_ { n },
            buffer_mask_ { detail::is_power_of_two( n ) ? n - 1 : 0 }
        {
            BOOST_ASSERT( n >= 2 );
            buffer_ = cell_allocator::allocate( n );

            for ( cell* c = buffer_; c != buffer_ + n; ++c )
                c->sequence.store( c - buffer_, detail::memory_order_relaxed );
        }

        ~runtime_storage()
        {
            if ( buffer_ )
                cell_allocator::deallocate( buffer_, buffer_capacity_ );
        }

        cell*        buffer_          = nullptr;
        const size_t buffer_capacity_ = 0;
        const size_t buffer_mask_     = 0; /* valid if capacity is power of two, else 0 */

        cell& get_cell( size_t pos )
        {
            size_t index = buffer_mask_ ? ( pos & buffer_mask_ ) : ( pos % buffer_capacity_ );
            return buffer_[ index ];
        }

        bool is_lock_free() const
        {
            return std::all_of( buffer_, buffer_ + buffer_capacity_, []( cell const& c ) {
                return c.sequence.is_lock_free();
            } );
        }
    };

    typedef std::conditional_t< has_capacity, compile_time_storage, runtime_storage > storage_type;

    struct implementation_defined
    {
        typedef cell_allocator allocator;
        typedef std::size_t    size_type;
    };

#endif

public:
    typedef T                                          value_type;
    typedef typename implementation_defined::allocator allocator;
    typedef typename implementation_defined::size_type size_type;

#ifndef BOOST_DOXYGEN_INVOKED
    [[deprecated( "is_lock_free() is not well-defined" )]]
    bool is_lock_free() const
    {
        return enqueue_pos_.is_lock_free() && dequeue_pos_.is_lock_free() && storage_.is_lock_free();
    }
#endif

    // ---- constructors ----

    /** Construct a queue with compile-time capacity.
     *
     *  Storage is allocated in a static buffer; no heap
     *  allocation is performed.
     *
     *  \pre Must specify a \c capacity<> argument >= 2.
     */
    bounded_ticket_queue()
#if !defined( BOOST_NO_CXX20_HDR_CONCEPTS ) || defined( BOOST_DOXYGEN_INVOKED )
        requires( has_capacity )
#endif
    {}

    /** Construct a queue with runtime capacity.
     *
     *  \param n Queue capacity. Must be >= 2. Not required to be
     *           a power of two, but power-of-two sizes use a
     *           fast masking path.
     *
     *  \pre Must \b not specify a \c capacity<> argument.
     */
#if !defined( BOOST_NO_CXX20_HDR_CONCEPTS ) || defined( BOOST_DOXYGEN_INVOKED )
    explicit bounded_ticket_queue( size_type n )
        requires( !has_capacity )
#else
    template < typename Enabler = std::enable_if< !has_capacity > >
    explicit bounded_ticket_queue( size_type n )
#endif
        :
        storage_( n )
    {}

    /** Construct a queue with runtime capacity and custom allocator.
     *
     *  \param n Queue capacity. Must be >= 2.
     *  \param alloc Allocator used for the cell storage. Its
     *               \c value_type is rebound to \c cell.
     *
     *  \pre Must \b not specify a \c capacity<> argument.
     */
#if !defined( BOOST_NO_CXX20_HDR_CONCEPTS ) || defined( BOOST_DOXYGEN_INVOKED )
    bounded_ticket_queue( size_type n, allocator const& alloc )
        requires( !has_capacity )
#else
    template < typename Enabler = std::enable_if< !has_capacity > >
    bounded_ticket_queue( size_type n, allocator const& alloc )
#endif
        :
        storage_( n, alloc )
    {}

    bounded_ticket_queue( const bounded_ticket_queue& )            = delete;
    bounded_ticket_queue& operator=( const bounded_ticket_queue& ) = delete;
    bounded_ticket_queue( bounded_ticket_queue&& )                 = delete;
    bounded_ticket_queue& operator=( bounded_ticket_queue&& )      = delete;

    /** Destroys the queue.
     */
    ~bounded_ticket_queue()
    {
        consume_all_impl< false >( []( T&& ) {} );
    }

    // ---- capacity / empty ----

    /** Check whether the queue is empty.
     *
     *  \returns true if the queue is empty, false otherwise.
     *
     *  \note The result is only accurate when no other thread
     *  modifies the queue concurrently.
     */
    bool empty() const
    {
        size_t dp = dequeue_pos_.load( detail::memory_order_acquire );
        size_t ep = enqueue_pos_.load( detail::memory_order_acquire );
        return dp == ep;
    }

    /** \returns the capacity of the queue.
     */
    size_type capacity() const
    {
        return storage_.buffer_capacity_;
    }

    // ---- push ----

    /** Pushes a value to the queue.
     *
     *  \returns true if the value was pushed, false if the queue
     *  is full.  With multiple consumers, push may block waiting
     *  for an in-progress pop to finish; see \ref bounded_ticket_queue_caveats "Caveats".
     *
     *  \note Thread-safe. Multiple producers may call push
     *  concurrently. Never allocates memory.
     */
    bool push( const T& t )
    {
        return do_push_impl< true >( t );
    }

    bool push( T&& t )
    {
        return do_push_impl< true >( std::move( t ) );
    }

    /** Pushes a value to the queue, allowing spurious failure.
     *
     *  Bounded-attempt variant of push(): does not wait for an
     *  in-progress pop to finish.  Only viable with
     *  multiple consumers, where false may be returned spuriously;
     *  see \ref bounded_ticket_queue_caveats "Caveats".
     *
     *  \returns true if the value was pushed, false if the queue
     *  was full or the operation failed spuriously.
     *
     *  \note Thread-safe. Multiple producers may call push
     *  concurrently. Never allocates memory.
     */
#if !defined( BOOST_NO_CXX20_HDR_CONCEPTS ) || defined( BOOST_DOXYGEN_INVOKED )
    template < typename U >
        requires( push_can_fail_spuriously && std::is_constructible< T, U&& >::value )
#else
    template < typename U,
               typename Enabler
               = typename std::enable_if< push_can_fail_spuriously && std::is_constructible< T, U&& >::value >::type >
#endif
    bool push( allow_spurious_failure_t, U&& t )
    {
        return do_push_impl< false >( std::forward< U >( t ) );
    }

    // ---- pop ----

    /** Pops an element from the queue.
     *
     *  \returns true if an element was popped, false if the queue
     *  was empty.  With multiple producers, pop may block waiting
     *  for an in-progress push to finish constructing its element; see \ref bounded_ticket_queue_caveats "Caveats".
     */
    bool pop( T& ret )
    {
        return pop< T >( ret );
    }

    /** Pops an element from the queue.
     *
     *  \tparam U type to receive the popped value; \c U must be
     *            constructible from \c T&& and assignable from
     *            \c U.
     *  \returns true if an element was popped, false if the queue
     *           was empty.  With multiple producers, pop may block
     *           waiting for an in-progress push to finish constructing its element;
     *           see \ref bounded_ticket_queue_caveats "Caveats".
     */
#if !defined( BOOST_NO_CXX20_HDR_CONCEPTS ) || defined( BOOST_DOXYGEN_INVOKED )
    template < typename U >
        requires( std::is_constructible< U, T&& >::value )
#else
    template < typename U, typename Enabler = typename std::enable_if< std::is_constructible< U, T&& >::value >::type >
#endif
    bool pop( U& ret )
    {
        return consume_one( [ & ]( T&& arg ) {
            ret = U( std::forward< T >( arg ) );
        } );
    }

    /** Pops an element from the queue, allowing spurious failure.
     *
     *  Bounded-attempt variant of pop(): does not wait for an
     *  in-progress push to finish constructing its element.  Only viable with
     *  multiple producers, where false may be returned spuriously;
     *  see \ref bounded_ticket_queue_caveats "Caveats".
     *
     *  \tparam U type to receive the popped value; \c U must be
     *            constructible from \c T&& and assignable from
     *            \c U.
     *  \returns true if an element was popped, false if the queue
     *           was empty or the operation failed spuriously.
     */
#if !defined( BOOST_NO_CXX20_HDR_CONCEPTS ) || defined( BOOST_DOXYGEN_INVOKED )
    template < typename U >
        requires( pop_can_fail_spuriously && std::is_constructible< U, T&& >::value )
#else
    template < typename U,
               typename Enabler
               = typename std::enable_if< pop_can_fail_spuriously && std::is_constructible< U, T&& >::value >::type >
#endif
    bool pop( allow_spurious_failure_t, U& ret )
    {
        return consume_one( allow_spurious_failure, [ & ]( T&& arg ) {
            ret = U( std::forward< T >( arg ) );
        } );
    }

#if !defined( BOOST_NO_CXX17_HDR_OPTIONAL ) || defined( BOOST_DOXYGEN_INVOKED )
    /** Pops an element, returning a std::optional<T>.
     *
     *  \returns std::optional containing the value on success,
     *          std::nullopt if no element was popped.  With
     *          multiple producers, pop may block waiting for an
     *          in-progress push to finish constructing its element; see \ref bounded_ticket_queue_caveats "Caveats".
     */
    std::optional< T > pop( uses_optional_t )
    {
        T to_dequeue;
        if ( pop( to_dequeue ) )
            return to_dequeue;
        else
            return std::nullopt;
    }

    /** Pops an element, returning a std::optional.
     *
     *  \tparam U type to receive the popped value; T must be
     *            convertible to U.
     *  \returns std::optional&lt;U&gt; containing the value on
     *           success, std::nullopt if no element was popped.
     *           With multiple producers, pop may block waiting
     *           for an in-progress push to finish constructing its
     *           element; see \ref bounded_ticket_queue_caveats "Caveats".
     */
    template < typename U >
    std::optional< U > pop( uses_optional_t )
    {
        U to_dequeue;
        if ( pop( to_dequeue ) )
            return to_dequeue;
        else
            return std::nullopt;
    }

    /** Pops an element, allowing spurious failure, returning std::optional.
     *
     *  Bounded-attempt variant of pop(uses_optional_t): does not
     *  wait for an in-progress push to finish constructing its element.  Only viable
     *  with multiple producers.  The `allow_spurious_failure` token
     *  may be passed in either argument order.
     *
     *  \returns std::optional containing the value on success,
     *          std::nullopt if no element was popped or the
     *          operation failed spuriously; see \ref bounded_ticket_queue_caveats "Caveats".
     */
#    if !defined( BOOST_NO_CXX20_HDR_CONCEPTS ) || defined( BOOST_DOXYGEN_INVOKED )
    template < typename U = T >
        requires( pop_can_fail_spuriously )
#    else
    template < typename U       = T,
               typename Enabler = typename std::enable_if< pop_can_fail_spuriously && ( sizeof( U ) > 0 ) >::type >
#    endif
    std::optional< U > pop( allow_spurious_failure_t, uses_optional_t )
    {
        U to_dequeue;
        if ( pop< U >( allow_spurious_failure, to_dequeue ) )
            return to_dequeue;
        else
            return std::nullopt;
    }

    /** Pops an element, allowing spurious failure, returning std::optional.
     *
     *  \copydoc pop(allow_spurious_failure_t, uses_optional_t)
     */
#    if !defined( BOOST_NO_CXX20_HDR_CONCEPTS ) || defined( BOOST_DOXYGEN_INVOKED )
    template < typename U = T >
        requires( pop_can_fail_spuriously )
#    else
    template < typename U       = T,
               typename Enabler = typename std::enable_if< pop_can_fail_spuriously && ( sizeof( U ) > 0 ) >::type >
#    endif
    std::optional< U > pop( uses_optional_t, allow_spurious_failure_t )
    {
        return pop< U >( allow_spurious_failure, uses_optional );
    }
#endif

    // ---- batch consumption ----

    /** Consumes one element via a functor.
     *
     *  Moves one element out of the slot, passes the resulting
     *  rvalue to the functor, and releases the slot for reuse
     *  once the functor returns.
     *
     *  \returns true if an element was consumed, false if none
     *  was.  With multiple producers, consume_one may block
     *  waiting for an in-progress push to finish constructing its element; see
     *  Caveats.
     */
    template < typename Functor >
    bool consume_one( Functor&& f )
    {
        return consume_one_impl< true >( std::forward< Functor >( f ) );
    }

    /** Consumes one element via a functor, allowing spurious failure.
     *
     *  Bounded-attempt variant of consume_one(): does not wait for an
     *  in-progress push to finish constructing its element.  Only viable with
     *  multiple producers, where false may be returned spuriously;
     *  see \ref bounded_ticket_queue_caveats "Caveats".
     *
     *  \returns true if an element was consumed, false if none
     *  was or the operation failed spuriously.
     */
#if !defined( BOOST_NO_CXX20_HDR_CONCEPTS ) || defined( BOOST_DOXYGEN_INVOKED )
    template < typename Functor >
        requires( pop_can_fail_spuriously )
#else
    // The sizeof conjunct makes the condition dependent on Functor, so
    // substitution failure is deferred from class instantiation to the call.
    template < typename Functor,
               typename Enabler = typename std::enable_if< pop_can_fail_spuriously && ( sizeof( Functor ) > 0 ) >::type >
#endif
    bool consume_one( allow_spurious_failure_t, Functor&& f )
    {
        return consume_one_impl< false >( std::forward< Functor >( f ) );
    }

    /** Consumes all elements via a functor.
     *
     *  Sequentially pops all elements and applies the functor to
     *  each.  With multiple producers, consume_all may block
     *  waiting for an in-progress push to finish constructing its
     *  element.
     *
     *  \returns the number of elements consumed.
     */
    template < typename Functor >
    size_t consume_all( Functor&& f )
    {
        return consume_all_impl< true >( std::forward< Functor >( f ) );
    }

    /** Consumes all currently available elements via a functor,
     *  allowing spurious failure.
     *
     *  Bounded-attempt variant of consume_all(): stops at the
     *  first element that is empty or fails spuriously, without
     *  waiting for an in-progress push to finish constructing its element.  Only
     *  viable with multiple producers; see \ref bounded_ticket_queue_caveats "Caveats".
     *
     *  \returns the number of elements consumed.
     */
#if !defined( BOOST_NO_CXX20_HDR_CONCEPTS ) || defined( BOOST_DOXYGEN_INVOKED )
    template < typename Functor >
        requires( pop_can_fail_spuriously )
#else
    // The sizeof conjunct makes the condition dependent on Functor, so
    // substitution failure is deferred from class instantiation to the call.
    template < typename Functor,
               typename Enabler = typename std::enable_if< pop_can_fail_spuriously && ( sizeof( Functor ) > 0 ) >::type >
#endif
    size_t consume_all( allow_spurious_failure_t, Functor&& f )
    {
        return consume_all_impl< false >( std::forward< Functor >( f ) );
    }

private:
#ifndef BOOST_DOXYGEN_INVOKED

    // ---- push implementation ----

    // Wait=true: spin while a consumer may be about to release the
    // cell (linearizable, may block).  Wait=false: fail immediately
    // (bounded attempt, may fail spuriously).
    template < bool Wait, typename U >
    bool do_push_impl( U&& t )
    {
        size_t pos = enqueue_pos_.load( detail::memory_order_relaxed );

        for ( ;; ) {
            cell&    c   = storage_.get_cell( pos );
            size_t   seq = c.sequence.load( detail::memory_order_acquire );
            intptr_t dif = intptr_t( seq ) - intptr_t( pos );

            if ( dif == 0 ) {
                BOOST_IF_CONSTEXPR ( is_single_producer ) {
                    enqueue_pos_.store( pos + 1, detail::memory_order_relaxed );
                } else {
                    if ( !enqueue_pos_.compare_exchange_weak( pos, pos + 1, detail::memory_order_relaxed ) )
                        continue;
                }
                c.construct_from( std::forward< U >( t ), pos + 1 );
                return true;
            }

            if ( dif < 0 ) {
                BOOST_IF_CONSTEXPR ( Wait ) {
                    if ( !is_single_consumer && pos >= storage_.buffer_capacity_
                         && dequeue_pos_.load( detail::memory_order_acquire ) > pos - storage_.buffer_capacity_ )
                        continue;
                }
                return false;
            }

            BOOST_IF_CONSTEXPR ( is_single_producer ) {
                return false;
            } else {
                pos = enqueue_pos_.load( detail::memory_order_relaxed );
            }
        }
    }

    // ---- consume_one implementation ----

    template < bool Wait, typename Functor >
    bool consume_one_impl( Functor&& f )
    {
        size_t pos = dequeue_pos_.load( detail::memory_order_relaxed );

        for ( ;; ) {
            cell&    c   = storage_.get_cell( pos );
            size_t   seq = c.sequence.load( detail::memory_order_acquire );
            intptr_t dif = intptr_t( seq ) - intptr_t( pos + 1 );

            if ( dif == 0 ) {
                BOOST_IF_CONSTEXPR ( !is_single_consumer ) {
                    if ( !dequeue_pos_.compare_exchange_weak( pos, pos + 1, detail::memory_order_relaxed ) )
                        continue;
                }
                f( c.take() );

                c.sequence.store( pos + storage_.buffer_capacity_, detail::memory_order_release );
                BOOST_IF_CONSTEXPR ( is_single_consumer ) {
                    dequeue_pos_.store( pos + 1, detail::memory_order_relaxed );
                }
                return true;
            }

            if ( dif < 0 ) {
                BOOST_IF_CONSTEXPR ( Wait ) {
                    if ( !is_single_producer && enqueue_pos_.load( detail::memory_order_acquire ) > pos )
                        continue;
                }
                return false;
            }

            BOOST_IF_CONSTEXPR ( is_single_consumer ) {
                return false;
            } else {
                pos = dequeue_pos_.load( detail::memory_order_relaxed );
            }
        }
    }

    template < bool Wait, typename Functor >
    size_t consume_all_impl( Functor&& f )
    {
        size_t element_count = 0;
        while ( consume_one_impl< Wait >( f ) )
            element_count += 1;

        return element_count;
    }

    // ---- data members ----

    alignas( detail::cacheline_bytes ) storage_type storage_;
    alignas( detail::hardware_destructive_interference_size ) detail::atomic< size_t > enqueue_pos_ { 0 };
    alignas( detail::hardware_destructive_interference_size ) detail::atomic< size_t > dequeue_pos_ { 0 };
#endif
};

}} // namespace boost::lockfree

#if defined( _MSC_VER )
#    pragma warning( pop )
#endif

#endif /* BOOST_LOCKFREE_BOUNDED_TICKET_QUEUE_HPP_INCLUDED */
