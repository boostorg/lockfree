//  Copyright (C) 2011 Tim Blechmann
//
//  Distributed under the Boost Software License, Version 1.0. (See
//  accompanying file LICENSE_1_0.txt or copy at
//  http://www.boost.org/LICENSE_1_0.txt)

#include <boost/lockfree/lockfree_forward.hpp>

#include <boost/lockfree/queue.hpp>
#include <boost/thread.hpp>

#define BOOST_TEST_MAIN
#ifdef BOOST_LOCKFREE_INCLUDE_TESTS
#    include <boost/test/included/unit_test.hpp>
#else
#    include <boost/test/unit_test.hpp>
#endif

#include <atomic>
#include <memory>
#include <stdexcept>
#include <thread>
#include <vector>


using namespace boost::lockfree;

BOOST_AUTO_TEST_CASE( simple_queue_test )
{
    queue< int > f( 64 );

    BOOST_TEST_WARN( f.is_lock_free() );

    BOOST_TEST_REQUIRE( f.empty() );
    f.push( 1 );
    f.push( 2 );

    int i1( 0 ), i2( 0 );

    BOOST_TEST_REQUIRE( f.pop( i1 ) );
    BOOST_TEST_REQUIRE( i1 == 1 );

    BOOST_TEST_REQUIRE( f.pop( i2 ) );
    BOOST_TEST_REQUIRE( i2 == 2 );
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( simple_queue_test_capacity )
{
    queue< int, capacity< 64 > > f;

    BOOST_TEST_WARN( f.is_lock_free() );

    BOOST_TEST_REQUIRE( f.empty() );
    f.push( 1 );
    f.push( 2 );

    int i1( 0 ), i2( 0 );

    BOOST_TEST_REQUIRE( f.pop( i1 ) );
    BOOST_TEST_REQUIRE( i1 == 1 );

    BOOST_TEST_REQUIRE( f.pop( i2 ) );
    BOOST_TEST_REQUIRE( i2 == 2 );
    BOOST_TEST_REQUIRE( f.empty() );
}


BOOST_AUTO_TEST_CASE( unsafe_queue_test )
{
    queue< int > f( 64 );

    BOOST_TEST_WARN( f.is_lock_free() );
    BOOST_TEST_REQUIRE( f.empty() );

    int i1( 0 ), i2( 0 );

    f.unsynchronized_push( 1 );
    f.unsynchronized_push( 2 );

    BOOST_TEST_REQUIRE( f.unsynchronized_pop( i1 ) );
    BOOST_TEST_REQUIRE( i1 == 1 );

    BOOST_TEST_REQUIRE( f.unsynchronized_pop( i2 ) );
    BOOST_TEST_REQUIRE( i2 == 2 );
    BOOST_TEST_REQUIRE( f.empty() );
}


BOOST_AUTO_TEST_CASE( queue_consume_one_test )
{
    queue< int > f( 64 );

    BOOST_TEST_WARN( f.is_lock_free() );
    BOOST_TEST_REQUIRE( f.empty() );

    f.push( 1 );
    f.push( 2 );

    bool success1 = f.consume_one( []( int i ) {
        BOOST_TEST_REQUIRE( i == 1 );
    } );

    bool success2 = f.consume_one( []( int i ) mutable {
        BOOST_TEST_REQUIRE( i == 2 );
    } );

    BOOST_TEST_REQUIRE( success1 );
    BOOST_TEST_REQUIRE( success2 );

    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( queue_consume_all_test )
{
    queue< int > f( 64 );

    BOOST_TEST_WARN( f.is_lock_free() );
    BOOST_TEST_REQUIRE( f.empty() );

    f.push( 1 );
    f.push( 2 );

    size_t consumed = f.consume_all( []( int i ) {} );

    BOOST_TEST_REQUIRE( consumed == 2u );

    BOOST_TEST_REQUIRE( f.empty() );
}


BOOST_AUTO_TEST_CASE( queue_convert_pop_test )
{
    queue< int* > f( 128 );
    BOOST_TEST_REQUIRE( f.empty() );
    f.push( new int( 1 ) );
    f.push( new int( 2 ) );
    f.push( new int( 3 ) );
    f.push( new int( 4 ) );

    {
        int* i1;

        BOOST_TEST_REQUIRE( f.pop( i1 ) );
        BOOST_TEST_REQUIRE( *i1 == 1 );
        delete i1;
    }


    {
        std::shared_ptr< int > i2;
        BOOST_TEST_REQUIRE( f.pop( i2 ) );
        BOOST_TEST_REQUIRE( *i2 == 2 );
    }

    {
        std::unique_ptr< int > i3;
        BOOST_TEST_REQUIRE( f.pop( i3 ) );

        BOOST_TEST_REQUIRE( *i3 == 3 );
    }

    {
        std::shared_ptr< int > i4;
        BOOST_TEST_REQUIRE( f.pop( i4 ) );

        BOOST_TEST_REQUIRE( *i4 == 4 );
    }


    BOOST_TEST_REQUIRE( f.empty() );
}

namespace {

// pops another element during the first conversion, as if a concurrent consumer had won the race for the element
struct reentrant_popper
{
    struct context
    {
        queue< int > q { 8 };
        int          conversions  = 0;
        int          popped_first = 0;
    };

    static context* ctx;

    reentrant_popper() = default;
    explicit reentrant_popper( int i ) :
        value( i )
    {
        if ( ++ctx->conversions == 1 )
            ctx->q.pop( ctx->popped_first );
    }

    int value = 0;
};

reentrant_popper::context* reentrant_popper::ctx = nullptr;

struct throwing_conversion
{
    throwing_conversion() = default;
    explicit throwing_conversion( int )
    {
        throw std::runtime_error( "conversion failed" );
    }
};

} // namespace

BOOST_AUTO_TEST_CASE( queue_convert_pop_converts_once )
{
    reentrant_popper::context ctx;
    reentrant_popper::ctx = &ctx;

    for ( int i : { 1, 2, 3 } )
        ctx.q.push( i );

    reentrant_popper out;
    BOOST_TEST_REQUIRE( ctx.q.pop( out ) );
    BOOST_TEST( ctx.conversions == 1 );
    BOOST_TEST( out.value == 1 );
    BOOST_TEST( ctx.popped_first == 2 );

    int last = 0;
    BOOST_TEST_REQUIRE( ctx.q.pop( last ) );
    BOOST_TEST( last == 3 );
    BOOST_TEST( ctx.q.empty() );

    reentrant_popper::ctx = nullptr;
}

BOOST_AUTO_TEST_CASE( queue_convert_pop_throwing_conversion )
{
    queue< int > f( 8 );
    for ( int i : { 1, 2, 3 } )
        f.push( i );

    throwing_conversion out;
    BOOST_CHECK_THROW( f.pop( out ), std::runtime_error );
    BOOST_CHECK_THROW( f.unsynchronized_pop( out ), std::runtime_error );

    // the elements are consumed, even if the conversion throws
    int last = 0;
    BOOST_TEST_REQUIRE( f.pop( last ) );
    BOOST_TEST( last == 3 );
    BOOST_TEST( f.empty() );
}

// every element must be owned by exactly one consumer
BOOST_AUTO_TEST_CASE( queue_convert_pop_concurrent )
{
    constexpr int thread_count = 4;
    constexpr int iterations   = 50000;

    queue< int* >                     f( 8 );
    std::vector< std::atomic< int > > popped( thread_count * iterations );
    for ( std::atomic< int >& count : popped )
        count = 0;

    std::vector< std::thread > threads;
    for ( int t = 0; t != thread_count; ++t ) {
        threads.emplace_back( [ &, t ] {
            for ( int i = 0; i != iterations; ++i ) {
                f.push( new int( t * iterations + i ) );

                std::unique_ptr< int > out;
                if ( f.pop( out ) )
                    popped[ *out ] += 1;
            }
        } );
    }
    for ( std::thread& thread : threads )
        thread.join();

    for ( std::unique_ptr< int > out; f.pop( out ); )
        popped[ *out ] += 1;

    int errors = 0;
    for ( std::atomic< int >& count : popped )
        errors += count != 1;
    BOOST_TEST( errors == 0 );
}

BOOST_AUTO_TEST_CASE( reserve_test )
{
    typedef boost::lockfree::queue< void* > memory_queue;

    memory_queue ms( 1 );
    ms.reserve( 1 );
    ms.reserve_unsafe( 1 );
}

BOOST_AUTO_TEST_CASE( queue_with_allocator )
{
    using allocator_type = std::allocator< char >;

    using queue_t = boost::lockfree::queue< char, boost::lockfree::allocator< allocator_type > >;
    using queue_with_capacity_t
        = boost::lockfree::queue< char, boost::lockfree::allocator< allocator_type >, boost::lockfree::capacity< 16 > >;

    auto allocator = queue_t::allocator {};

    {
        queue_with_capacity_t q_with_allocator {
            allocator,
        };
        queue_t q_with_size_and_allocator {
            5,
            allocator,
        };
    }
    {
        queue_with_capacity_t q_with_allocator {
            allocator_type {},
        };
        queue_t q_with_size_and_allocator {
            5,
            allocator_type {},
        };
    }
}

BOOST_AUTO_TEST_CASE( move_semantics )
{
    boost::lockfree::queue< int, boost::lockfree::capacity< 128 > > stk;

    stk.push( 0 );
    stk.push( 1 );

    auto two = 2;
    stk.push( std::move( two ) );

    int out;
    BOOST_TEST_REQUIRE( stk.pop( out ) );
    BOOST_TEST_REQUIRE( out == 0 );

    stk.consume_one( []( int one ) {
        BOOST_TEST_REQUIRE( one == 1 );
    } );

    stk.consume_all( []( int ) {} );
}


BOOST_AUTO_TEST_CASE( queue_uses_optional )
{
    boost::lockfree::queue< int > stk( 5 );

    bool pop_to_nullopt = stk.pop( boost::lockfree::uses_optional ) == std::nullopt;
    BOOST_TEST_REQUIRE( pop_to_nullopt );

    stk.push( 53 );
    bool pop_to_optional = stk.pop( boost::lockfree::uses_optional ) == 53;
    BOOST_TEST_REQUIRE( pop_to_optional );
}

BOOST_AUTO_TEST_CASE( queue_uses_optional_capacity )
{
    boost::lockfree::queue< int, boost::lockfree::capacity< 64 > > stk;

    bool pop_to_nullopt = stk.pop( boost::lockfree::uses_optional ) == std::nullopt;
    BOOST_TEST_REQUIRE( pop_to_nullopt );

    stk.push( 53 );
    bool pop_to_optional = stk.pop( boost::lockfree::uses_optional ) == 53;
    BOOST_TEST_REQUIRE( pop_to_optional );
}


BOOST_AUTO_TEST_CASE( fixed_size_queue_test_exhausted )
{
    queue< int, capacity< 2 > > f;

    BOOST_TEST_REQUIRE( f.push( 1 ) );
    BOOST_TEST_REQUIRE( f.push( 2 ) );
    BOOST_TEST_REQUIRE( !f.push( 3 ) );

    int out;
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 1 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 2 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( bounded_queue_test_exhausted )
{
    queue< int > f( 2 );

    BOOST_TEST_REQUIRE( f.bounded_push( 1 ) );
    BOOST_TEST_REQUIRE( f.bounded_push( 2 ) );
    BOOST_TEST_REQUIRE( !f.bounded_push( 3 ) );

    int out;
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 1 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 2 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( queue_unsynchronized_push_const_ref )
{
    queue< int > f( 64 );

    BOOST_TEST_REQUIRE( f.empty() );

    const int a = 42;
    const int b = 43;

    f.unsynchronized_push( a );
    f.unsynchronized_push( b );

    int i1( 0 ), i2( 0 );
    BOOST_TEST_REQUIRE( f.unsynchronized_pop( i1 ) );
    BOOST_TEST_REQUIRE( i1 == 42 );
    BOOST_TEST_REQUIRE( f.unsynchronized_pop( i2 ) );
    BOOST_TEST_REQUIRE( i2 == 43 );
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( queue_consume_one_capacity_test )
{
    queue< int, capacity< 64 > > f;

    BOOST_TEST_REQUIRE( f.empty() );

    f.push( 10 );
    f.push( 20 );

    bool success1 = f.consume_one( []( int i ) {
        BOOST_TEST_REQUIRE( i == 10 );
    } );

    bool success2 = f.consume_one( []( int i ) {
        BOOST_TEST_REQUIRE( i == 20 );
    } );

    BOOST_TEST_REQUIRE( success1 );
    BOOST_TEST_REQUIRE( success2 );
    BOOST_TEST_REQUIRE( !f.consume_one( []( int ) {} ) );
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( queue_consume_all_capacity_test )
{
    queue< int, capacity< 64 > > f;

    BOOST_TEST_REQUIRE( f.empty() );

    f.push( 1 );
    f.push( 2 );
    f.push( 3 );

    size_t consumed = f.consume_all( []( int ) {} );

    BOOST_TEST_REQUIRE( consumed == 3u );
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( queue_empty_pop_test )
{
    queue< int > f( 64 );

    int out = 0xDEAD;
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( !f.unsynchronized_pop( out ) );
    BOOST_TEST_REQUIRE( !f.consume_one( []( int ) {} ) );
    BOOST_TEST_REQUIRE( f.consume_all( []( int ) {} ) == 0u );
}

BOOST_AUTO_TEST_CASE( queue_push_pop_many )
{
    queue< int > f( 64 );

    for ( int i = 0; i < 100; ++i )
        BOOST_TEST_REQUIRE( f.push( i ) );

    for ( int i = 0; i < 100; ++i ) {
        int out;
        BOOST_TEST_REQUIRE( f.pop( out ) );
        BOOST_TEST_REQUIRE( out == i );
    }
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( queue_push_pop_many_capacity )
{
    queue< int, capacity< 128 > > f;

    for ( int i = 0; i < 100; ++i )
        BOOST_TEST_REQUIRE( f.push( i ) );

    for ( int i = 0; i < 100; ++i ) {
        int out;
        BOOST_TEST_REQUIRE( f.pop( out ) );
        BOOST_TEST_REQUIRE( out == i );
    }
    BOOST_TEST_REQUIRE( f.empty() );
}
