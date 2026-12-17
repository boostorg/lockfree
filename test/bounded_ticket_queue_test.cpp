//  Copyright (C) 2026 Tim Blechmann
//
//  Distributed under the Boost Software License, Version 1.0. (See
//  accompanying file LICENSE_1_0.txt or copy at
//  http://www.boost.org/LICENSE_1_0.txt)

#include <boost/lockfree/bounded_ticket_queue.hpp>

#define BOOST_TEST_MAIN
#ifdef BOOST_LOCKFREE_INCLUDE_TESTS
#    include <boost/test/included/unit_test.hpp>
#else
#    include <boost/test/unit_test.hpp>
#endif

#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <thread>

using namespace boost::lockfree;

// ---- MPMC (multi-producer, multi-consumer, both false) -----

BOOST_AUTO_TEST_CASE( mpmc_simple_test )
{
    bounded_ticket_queue< int > f( 64 );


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

BOOST_AUTO_TEST_CASE( mpmc_simple_test_capacity )
{
    bounded_ticket_queue< int, capacity< 64 > > f;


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

BOOST_AUTO_TEST_CASE( mpmc_exhausted )
{
    bounded_ticket_queue< int > f( 4 );

    BOOST_TEST_REQUIRE( f.push( 1 ) );
    BOOST_TEST_REQUIRE( f.push( 2 ) );
    BOOST_TEST_REQUIRE( f.push( 3 ) );
    BOOST_TEST_REQUIRE( f.push( 4 ) );
    BOOST_TEST_REQUIRE( !f.push( 5 ) );

    int out;
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 1 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 2 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 3 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 4 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( mpmc_exhausted_capacity )
{
    bounded_ticket_queue< int, capacity< 4 > > f;

    BOOST_TEST_REQUIRE( f.push( 1 ) );
    BOOST_TEST_REQUIRE( f.push( 2 ) );
    BOOST_TEST_REQUIRE( f.push( 3 ) );
    BOOST_TEST_REQUIRE( f.push( 4 ) );
    BOOST_TEST_REQUIRE( !f.push( 5 ) );

    int out;
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 1 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 2 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 3 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 4 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( mpmc_consume_one_test )
{
    bounded_ticket_queue< int > f( 64 );

    BOOST_TEST_REQUIRE( f.empty() );

    f.push( 1 );
    f.push( 2 );

    bool success1 = f.consume_one( []( int i ) {
        BOOST_TEST_REQUIRE( i == 1 );
    } );

    bool success2 = f.consume_one( []( int i ) {
        BOOST_TEST_REQUIRE( i == 2 );
    } );

    BOOST_TEST_REQUIRE( success1 );
    BOOST_TEST_REQUIRE( success2 );

    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( mpmc_consume_all_test )
{
    bounded_ticket_queue< int > f( 64 );

    BOOST_TEST_REQUIRE( f.empty() );

    f.push( 1 );
    f.push( 2 );

    size_t consumed = f.consume_all( []( int i ) {} );

    BOOST_TEST_REQUIRE( consumed == 2u );

    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( mpmc_convert_pop_test )
{
    bounded_ticket_queue< int* > f( 128 );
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
        boost::shared_ptr< int > i2;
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

BOOST_AUTO_TEST_CASE( mpmc_with_allocator )
{
    using allocator_type = std::allocator< char >;

    using queue_t = bounded_ticket_queue< char, allocator< allocator_type > >;

    auto allocator = queue_t::allocator {};

    {
        queue_t q_with_size_and_allocator {
            16,
            allocator,
        };
    }
    {
        queue_t q_with_size_and_allocator {
            16,
            allocator_type {},
        };
    }
}

BOOST_AUTO_TEST_CASE( mpmc_move_semantics )
{
    bounded_ticket_queue< int, capacity< 128 > > q;

    q.push( 0 );
    q.push( 1 );

    auto two = 2;
    q.push( std::move( two ) );

    int out;
    BOOST_TEST_REQUIRE( q.pop( out ) );
    BOOST_TEST_REQUIRE( out == 0 );

    q.consume_one( []( int one ) {
        BOOST_TEST_REQUIRE( one == 1 );
    } );

    q.consume_all( []( int ) {} );
}

#if !defined( BOOST_NO_CXX17_HDR_OPTIONAL )

BOOST_AUTO_TEST_CASE( mpmc_uses_optional )
{
    bounded_ticket_queue< int > stk( 8 );

    bool pop_to_nullopt = stk.pop( uses_optional ) == std::nullopt;
    BOOST_TEST_REQUIRE( pop_to_nullopt );

    stk.push( 53 );
    bool pop_to_optional = stk.pop( uses_optional ) == 53;
    BOOST_TEST_REQUIRE( pop_to_optional );
}

BOOST_AUTO_TEST_CASE( mpmc_uses_optional_capacity )
{
    bounded_ticket_queue< int, capacity< 64 > > q;

    bool pop_to_nullopt = q.pop( uses_optional ) == std::nullopt;
    BOOST_TEST_REQUIRE( pop_to_nullopt );

    q.push( 53 );
    bool pop_to_optional = q.pop( uses_optional ) == 53;
    BOOST_TEST_REQUIRE( pop_to_optional );
}

#endif

BOOST_AUTO_TEST_CASE( mpmc_empty_pop_test )
{
    bounded_ticket_queue< int > f( 64 );

    int out = 0xDEAD;
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( !f.consume_one( []( int ) {} ) );
    BOOST_TEST_REQUIRE( f.consume_all( []( int ) {} ) == 0u );
}

BOOST_AUTO_TEST_CASE( mpmc_push_pop_many )
{
    bounded_ticket_queue< int > f( 128 );

    for ( int i = 0; i < 100; ++i )
        BOOST_TEST_REQUIRE( f.push( i ) );

    for ( int i = 0; i < 100; ++i ) {
        int out;
        BOOST_TEST_REQUIRE( f.pop( out ) );
        BOOST_TEST_REQUIRE( out == i );
    }
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( mpmc_push_pop_many_capacity )
{
    bounded_ticket_queue< int, capacity< 128 > > f;

    for ( int i = 0; i < 100; ++i )
        BOOST_TEST_REQUIRE( f.push( i ) );

    for ( int i = 0; i < 100; ++i ) {
        int out;
        BOOST_TEST_REQUIRE( f.pop( out ) );
        BOOST_TEST_REQUIRE( out == i );
    }
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( mpmc_move_only_types )
{
    bounded_ticket_queue< std::unique_ptr< int >, capacity< 128 > > q;

    q.push( std::make_unique< int >( 0 ) );
    q.push( std::make_unique< int >( 1 ) );

    auto two = std::make_unique< int >( 2 );
    q.push( std::move( two ) );

    std::unique_ptr< int > out;
    BOOST_TEST_REQUIRE( q.pop( out ) );
    BOOST_TEST_REQUIRE( *out == 0 );

    q.consume_one( []( std::unique_ptr< int > one ) {
        BOOST_TEST_REQUIRE( *one == 1 );
    } );

    q.consume_all( []( std::unique_ptr< int > ) {} );
}

BOOST_AUTO_TEST_CASE( mpmc_wrap_around )
{
    bounded_ticket_queue< int > f( 4 );

    BOOST_TEST_REQUIRE( f.push( 10 ) );
    BOOST_TEST_REQUIRE( f.push( 20 ) );
    BOOST_TEST_REQUIRE( f.push( 30 ) );
    BOOST_TEST_REQUIRE( f.push( 40 ) );
    BOOST_TEST_REQUIRE( !f.push( 50 ) );

    int out;
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 10 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 20 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 30 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 40 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );

    BOOST_TEST_REQUIRE( f.push( 50 ) );
    BOOST_TEST_REQUIRE( f.push( 60 ) );
    BOOST_TEST_REQUIRE( f.push( 70 ) );
    BOOST_TEST_REQUIRE( f.push( 80 ) );
    BOOST_TEST_REQUIRE( !f.push( 90 ) );

    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 50 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 60 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 70 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 80 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );
}

// ---- MPSC (single_consumer<true>) ----

BOOST_AUTO_TEST_CASE( mpsc_simple_test )
{
    bounded_ticket_queue< int, single_consumer< true > > f( 64 );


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

BOOST_AUTO_TEST_CASE( mpsc_simple_test_capacity )
{
    bounded_ticket_queue< int, capacity< 64 >, single_consumer< true > > f;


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

BOOST_AUTO_TEST_CASE( mpsc_exhausted )
{
    bounded_ticket_queue< int, single_consumer< true > > f( 4 );

    BOOST_TEST_REQUIRE( f.push( 1 ) );
    BOOST_TEST_REQUIRE( f.push( 2 ) );
    BOOST_TEST_REQUIRE( f.push( 3 ) );
    BOOST_TEST_REQUIRE( f.push( 4 ) );
    BOOST_TEST_REQUIRE( !f.push( 5 ) );

    int out;
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 1 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 2 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 3 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 4 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( mpsc_consume_one_test )
{
    bounded_ticket_queue< int, single_consumer< true > > f( 64 );

    BOOST_TEST_REQUIRE( f.empty() );

    f.push( 1 );
    f.push( 2 );

    bool success1 = f.consume_one( []( int i ) {
        BOOST_TEST_REQUIRE( i == 1 );
    } );

    bool success2 = f.consume_one( []( int i ) {
        BOOST_TEST_REQUIRE( i == 2 );
    } );

    BOOST_TEST_REQUIRE( success1 );
    BOOST_TEST_REQUIRE( success2 );

    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( mpsc_consume_all_test )
{
    bounded_ticket_queue< int, single_consumer< true > > f( 64 );

    BOOST_TEST_REQUIRE( f.empty() );

    f.push( 1 );
    f.push( 2 );

    size_t consumed = f.consume_all( []( int i ) {} );

    BOOST_TEST_REQUIRE( consumed == 2u );

    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( mpsc_convert_pop_test )
{
    bounded_ticket_queue< int*, single_consumer< true > > f( 128 );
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
        boost::shared_ptr< int > i2;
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

BOOST_AUTO_TEST_CASE( mpsc_with_allocator )
{
    using queue_t = bounded_ticket_queue< char, allocator< std::allocator< char > >, single_consumer< true > >;

    auto allocator = queue_t::allocator {};

    {
        queue_t q_with_size_and_allocator { 16, allocator };
    }
    {
        queue_t q_with_size_and_allocator { 16, std::allocator< char > {} };
    }
}

BOOST_AUTO_TEST_CASE( mpsc_move_semantics )
{
    bounded_ticket_queue< int, capacity< 128 >, single_consumer< true > > q;

    q.push( 0 );
    q.push( 1 );

    auto two = 2;
    q.push( std::move( two ) );

    int out;
    BOOST_TEST_REQUIRE( q.pop( out ) );
    BOOST_TEST_REQUIRE( out == 0 );

    q.consume_one( []( int one ) {
        BOOST_TEST_REQUIRE( one == 1 );
    } );

    q.consume_all( []( int ) {} );
}

BOOST_AUTO_TEST_CASE( mpsc_empty_pop_test )
{
    bounded_ticket_queue< int, single_consumer< true > > f( 64 );

    int out = 0xDEAD;
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( !f.consume_one( []( int ) {} ) );
    BOOST_TEST_REQUIRE( f.consume_all( []( int ) {} ) == 0u );
}

BOOST_AUTO_TEST_CASE( mpsc_push_pop_many )
{
    bounded_ticket_queue< int, single_consumer< true > > f( 128 );

    for ( int i = 0; i < 100; ++i )
        BOOST_TEST_REQUIRE( f.push( i ) );

    for ( int i = 0; i < 100; ++i ) {
        int out;
        BOOST_TEST_REQUIRE( f.pop( out ) );
        BOOST_TEST_REQUIRE( out == i );
    }
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( mpsc_move_only_types )
{
    bounded_ticket_queue< std::unique_ptr< int >, capacity< 128 >, single_consumer< true > > q;

    q.push( std::make_unique< int >( 0 ) );
    q.push( std::make_unique< int >( 1 ) );

    auto two = std::make_unique< int >( 2 );
    q.push( std::move( two ) );

    std::unique_ptr< int > out;
    BOOST_TEST_REQUIRE( q.pop( out ) );
    BOOST_TEST_REQUIRE( *out == 0 );

    q.consume_one( []( std::unique_ptr< int > one ) {
        BOOST_TEST_REQUIRE( *one == 1 );
    } );

    q.consume_all( []( std::unique_ptr< int > ) {} );
}

BOOST_AUTO_TEST_CASE( mpsc_wrap_around )
{
    bounded_ticket_queue< int, single_consumer< true > > f( 4 );

    BOOST_TEST_REQUIRE( f.push( 10 ) );
    BOOST_TEST_REQUIRE( f.push( 20 ) );
    BOOST_TEST_REQUIRE( f.push( 30 ) );
    BOOST_TEST_REQUIRE( f.push( 40 ) );
    BOOST_TEST_REQUIRE( !f.push( 50 ) );

    int out;
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 10 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 20 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 30 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 40 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );

    BOOST_TEST_REQUIRE( f.push( 50 ) );
    BOOST_TEST_REQUIRE( f.push( 60 ) );
    BOOST_TEST_REQUIRE( f.push( 70 ) );
    BOOST_TEST_REQUIRE( f.push( 80 ) );
    BOOST_TEST_REQUIRE( !f.push( 90 ) );

    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 50 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 60 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 70 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 80 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );
}

// ---- SPMC (single_producer<true>) ----

BOOST_AUTO_TEST_CASE( spmc_simple_test )
{
    bounded_ticket_queue< int, single_producer< true > > f( 64 );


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

BOOST_AUTO_TEST_CASE( spmc_exhausted )
{
    bounded_ticket_queue< int, single_producer< true > > f( 4 );

    BOOST_TEST_REQUIRE( f.push( 1 ) );
    BOOST_TEST_REQUIRE( f.push( 2 ) );
    BOOST_TEST_REQUIRE( f.push( 3 ) );
    BOOST_TEST_REQUIRE( f.push( 4 ) );
    BOOST_TEST_REQUIRE( !f.push( 5 ) );

    int out;
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 1 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 2 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 3 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 4 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( spmc_consume_all_test )
{
    bounded_ticket_queue< int, single_producer< true > > f( 64 );

    BOOST_TEST_REQUIRE( f.empty() );

    f.push( 1 );
    f.push( 2 );

    size_t consumed = f.consume_all( []( int i ) {} );

    BOOST_TEST_REQUIRE( consumed == 2u );
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( spmc_push_pop_many )
{
    bounded_ticket_queue< int, single_producer< true > > f( 128 );

    for ( int i = 0; i < 100; ++i )
        BOOST_TEST_REQUIRE( f.push( i ) );

    for ( int i = 0; i < 100; ++i ) {
        int out;
        BOOST_TEST_REQUIRE( f.pop( out ) );
        BOOST_TEST_REQUIRE( out == i );
    }
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( spmc_wrap_around )
{
    bounded_ticket_queue< int, single_producer< true > > f( 4 );

    BOOST_TEST_REQUIRE( f.push( 10 ) );
    BOOST_TEST_REQUIRE( f.push( 20 ) );
    BOOST_TEST_REQUIRE( f.push( 30 ) );
    BOOST_TEST_REQUIRE( f.push( 40 ) );
    BOOST_TEST_REQUIRE( !f.push( 50 ) );

    int out;
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 10 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 20 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 30 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 40 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );

    BOOST_TEST_REQUIRE( f.push( 50 ) );
    BOOST_TEST_REQUIRE( f.push( 60 ) );
    BOOST_TEST_REQUIRE( f.push( 70 ) );
    BOOST_TEST_REQUIRE( f.push( 80 ) );
    BOOST_TEST_REQUIRE( !f.push( 90 ) );

    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 50 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 60 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 70 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 80 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );
}

// ---- SPSC (single_producer<true>, single_consumer<true>) ----

BOOST_AUTO_TEST_CASE( spsc_simple_test )
{
    bounded_ticket_queue< int, single_producer< true >, single_consumer< true > > f( 64 );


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

BOOST_AUTO_TEST_CASE( spsc_simple_test_capacity )
{
    bounded_ticket_queue< int, capacity< 64 >, single_producer< true >, single_consumer< true > > f;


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

BOOST_AUTO_TEST_CASE( spsc_exhausted )
{
    bounded_ticket_queue< int, single_producer< true >, single_consumer< true > > f( 4 );

    BOOST_TEST_REQUIRE( f.push( 1 ) );
    BOOST_TEST_REQUIRE( f.push( 2 ) );
    BOOST_TEST_REQUIRE( f.push( 3 ) );
    BOOST_TEST_REQUIRE( f.push( 4 ) );
    BOOST_TEST_REQUIRE( !f.push( 5 ) );

    int out;
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 1 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 2 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 3 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 4 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( spsc_consume_all_test )
{
    bounded_ticket_queue< int, single_producer< true >, single_consumer< true > > f( 64 );

    BOOST_TEST_REQUIRE( f.empty() );

    f.push( 1 );
    f.push( 2 );

    size_t consumed = f.consume_all( []( int i ) {} );

    BOOST_TEST_REQUIRE( consumed == 2u );
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( spsc_push_pop_many )
{
    bounded_ticket_queue< int, single_producer< true >, single_consumer< true > > f( 128 );

    for ( int i = 0; i < 100; ++i )
        BOOST_TEST_REQUIRE( f.push( i ) );

    for ( int i = 0; i < 100; ++i ) {
        int out;
        BOOST_TEST_REQUIRE( f.pop( out ) );
        BOOST_TEST_REQUIRE( out == i );
    }
    BOOST_TEST_REQUIRE( f.empty() );
}

BOOST_AUTO_TEST_CASE( spsc_wrap_around )
{
    bounded_ticket_queue< int, single_producer< true >, single_consumer< true > > f( 4 );

    BOOST_TEST_REQUIRE( f.push( 10 ) );
    BOOST_TEST_REQUIRE( f.push( 20 ) );
    BOOST_TEST_REQUIRE( f.push( 30 ) );
    BOOST_TEST_REQUIRE( f.push( 40 ) );
    BOOST_TEST_REQUIRE( !f.push( 50 ) );

    int out;
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 10 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 20 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 30 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 40 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );

    BOOST_TEST_REQUIRE( f.push( 50 ) );
    BOOST_TEST_REQUIRE( f.push( 60 ) );
    BOOST_TEST_REQUIRE( f.push( 70 ) );
    BOOST_TEST_REQUIRE( f.push( 80 ) );
    BOOST_TEST_REQUIRE( !f.push( 90 ) );

    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 50 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 60 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 70 );
    BOOST_TEST_REQUIRE( f.pop( out ) );
    BOOST_TEST_REQUIRE( out == 80 );
    BOOST_TEST_REQUIRE( !f.pop( out ) );
    BOOST_TEST_REQUIRE( f.empty() );
}

// ---- weak failure semantics with multiple producers/consumers ----

namespace {

struct gated_value
{
    int id = 0;

    gated_value() = default;
    explicit gated_value( int i ) :
        id( i )
    {}
    gated_value( const gated_value& other ) :
        id( other.id )
    {
        maybe_block();
    }
    gated_value( gated_value&& other ) :
        id( other.id )
    {
        maybe_block();
    }
    gated_value& operator=( const gated_value& ) = default;
    gated_value& operator=( gated_value&& )      = default;
    ~gated_value()                               = default;

    static void arm()
    {
        entered.store( false );
        release.store( false );
        armed.store( true );
    }
    static void wait_until_entered()
    {
        while ( !entered.load() )
            std::this_thread::yield();
    }
    static void open()
    {
        release.store( true );
    }

private:
    static void maybe_block()
    {
        if ( !armed.exchange( false ) )
            return;
        entered.store( true );
        while ( !release.load() )
            std::this_thread::yield();
    }

    static std::atomic< bool > armed;
    static std::atomic< bool > entered;
    static std::atomic< bool > release;
};

std::atomic< bool > gated_value::armed { false };
std::atomic< bool > gated_value::entered { false };
std::atomic< bool > gated_value::release { false };

} // namespace

// ---- allow_spurious_failure: bounded-attempt (spurious) semantics ----

BOOST_AUTO_TEST_CASE( mpmc_allow_spurious_failure_pop_may_fail_spuriously_despite_completed_push )
{
    bounded_ticket_queue< gated_value > q( 4 );

    gated_value first { 0 };
    gated_value second { 1 };

    gated_value::arm();
    bool        first_pushed = false;
    std::thread producer( [ & ] {
        first_pushed = q.push( first );
    } );
    gated_value::wait_until_entered();

    const bool second_pushed = q.push( second );

    gated_value  out;
    const bool   popped_token       = q.pop( allow_spurious_failure, out );
    const bool   consumed_token     = q.consume_one( allow_spurious_failure, []( gated_value&& ) {} );
    const size_t consumed_all_token = q.consume_all( allow_spurious_failure, []( gated_value&& ) {} );

#if !defined( BOOST_NO_CXX17_HDR_OPTIONAL )
    const auto optional_token_first        = q.pop( allow_spurious_failure, uses_optional );
    const auto optional_token_second       = q.pop( uses_optional, allow_spurious_failure );
    const bool optional_token_first_empty  = !optional_token_first;
    const bool optional_token_second_empty = !optional_token_second;
    BOOST_TEST_REQUIRE( optional_token_first_empty );
    BOOST_TEST_REQUIRE( optional_token_second_empty );
#endif

    gated_value::open();
    producer.join();

    BOOST_TEST_REQUIRE( first_pushed );
    BOOST_TEST_REQUIRE( second_pushed );
    BOOST_TEST_REQUIRE( !popped_token );
    BOOST_TEST_REQUIRE( !consumed_token );
    BOOST_TEST_REQUIRE( consumed_all_token == 0u );

    BOOST_TEST_REQUIRE( q.pop( out ) );
    BOOST_TEST_REQUIRE( out.id == 0 );
    BOOST_TEST_REQUIRE( q.pop( out ) );
    BOOST_TEST_REQUIRE( out.id == 1 );
    BOOST_TEST_REQUIRE( !q.pop( out ) );
    BOOST_TEST_REQUIRE( q.empty() );
}

BOOST_AUTO_TEST_CASE( spmc_allow_spurious_failure_push_may_fail_spuriously_despite_completed_pop )
{
    bounded_ticket_queue< int, single_producer< true > > q( 2 );

    BOOST_TEST_REQUIRE( q.push( 1 ) );
    BOOST_TEST_REQUIRE( q.push( 2 ) );

    std::atomic< bool > entered { false };
    std::atomic< bool > release { false };
    int                 first_consumed = 0;

    std::thread consumer( [ & ] {
        q.consume_one( [ & ]( int&& v ) {
            first_consumed = v;
            entered.store( true );
            while ( !release.load() )
                std::this_thread::yield();
        } );
    } );
    while ( !entered.load() )
        std::this_thread::yield();

    int        second_consumed              = 0;
    bool       second_popped                = q.consume_one( [ & ]( int&& v ) {
        second_consumed = v;
    } );
    const bool pushed_despite_completed_pop = q.push( allow_spurious_failure, 3 );

    release.store( true );
    consumer.join();

    const bool pushed_after_release = q.push( 3 );

    BOOST_TEST_REQUIRE( first_consumed == 1 );
    BOOST_TEST_REQUIRE( second_popped );
    BOOST_TEST_REQUIRE( second_consumed == 2 );
    BOOST_TEST_REQUIRE( !pushed_despite_completed_pop );
    BOOST_TEST_REQUIRE( pushed_after_release );

    int out = 0;
    BOOST_TEST_REQUIRE( q.pop( out ) );
    BOOST_TEST_REQUIRE( out == 3 );
    BOOST_TEST_REQUIRE( !q.pop( out ) );
    BOOST_TEST_REQUIRE( q.empty() );
}

#if !defined( BOOST_NO_CXX17_HDR_OPTIONAL )
BOOST_AUTO_TEST_CASE( mpmc_allow_spurious_failure_optional_both_orders )
{
    bounded_ticket_queue< int > q( 4 );

    BOOST_TEST_REQUIRE( q.push( 1 ) );
    BOOST_TEST_REQUIRE( q.push( 2 ) );

    auto a    = q.pop( allow_spurious_failure, uses_optional );
    bool a_ok = a && *a == 1;
    BOOST_TEST_REQUIRE( a_ok );
    auto b    = q.pop( uses_optional, allow_spurious_failure );
    bool b_ok = b && *b == 2;
    BOOST_TEST_REQUIRE( b_ok );
    auto c       = q.pop< long >( allow_spurious_failure, uses_optional );
    bool c_empty = !c;
    BOOST_TEST_REQUIRE( c_empty );
    auto d       = q.pop< long >( uses_optional, allow_spurious_failure );
    bool d_empty = !d;
    BOOST_TEST_REQUIRE( d_empty );

    BOOST_TEST_REQUIRE( q.push( 3 ) );
    auto e    = q.pop< long >( uses_optional, allow_spurious_failure );
    bool e_ok = e && *e == 3;
    BOOST_TEST_REQUIRE( e_ok );

    // untagged optional pop is strict: nullopt only when empty
    auto f       = q.pop( uses_optional );
    bool f_empty = !f;
    BOOST_TEST_REQUIRE( f_empty );

    BOOST_TEST_REQUIRE( q.push( 4 ) );
    BOOST_TEST_REQUIRE( q.push( 5 ) );
    BOOST_TEST_REQUIRE( q.consume_all( allow_spurious_failure, []( int&& ) {} ) == 2u );
    BOOST_TEST_REQUIRE( q.empty() );
}
#endif

// ---- untagged operations: strict (linearizable) failure semantics ----

BOOST_AUTO_TEST_CASE( mpmc_untagged_pop_waits_for_unpublished_head )
{
    bounded_ticket_queue< gated_value > q( 4 );

    gated_value first { 0 };
    gated_value second { 1 };

    gated_value::arm();
    bool        first_pushed = false;
    std::thread producer( [ & ] {
        first_pushed = q.push( first );
    } );
    gated_value::wait_until_entered();

    const bool second_pushed = q.push( second );

    struct pop_result
    {
        bool popped = false;
        int  id     = -1;
    };

    std::atomic< bool > pop_started { false };
    auto                consumer = std::async( std::launch::async, [ & ] {
        gated_value out;
        pop_started.store( true );
        pop_result result;
        result.popped = q.pop( out );
        if ( result.popped )
            result.id = out.id;
        return result;
    } );
    while ( !pop_started.load() )
        std::this_thread::yield();

    const bool returned_before_release = consumer.wait_for( std::chrono::milliseconds( 100 ) )
                                         != std::future_status::timeout;

    gated_value::open();
    producer.join();
    const pop_result result = consumer.get();

    BOOST_TEST_REQUIRE( first_pushed );
    BOOST_TEST_REQUIRE( second_pushed );
    BOOST_TEST_REQUIRE( !returned_before_release );
    BOOST_TEST_REQUIRE( result.popped );
    BOOST_TEST_REQUIRE( result.id == 0 );

    gated_value out;
    BOOST_TEST_REQUIRE( q.pop( out ) );
    BOOST_TEST_REQUIRE( out.id == 1 );
    BOOST_TEST_REQUIRE( !q.pop( out ) );
    BOOST_TEST_REQUIRE( q.empty() );
}

BOOST_AUTO_TEST_CASE( spmc_untagged_push_waits_for_unreleased_slot )
{
    bounded_ticket_queue< int, single_producer< true > > q( 2 );

    BOOST_TEST_REQUIRE( q.push( 1 ) );
    BOOST_TEST_REQUIRE( q.push( 2 ) );

    std::atomic< bool > entered { false };
    std::atomic< bool > release { false };
    int                 first_consumed = 0;
    std::thread         consumer( [ & ] {
        q.consume_one( [ & ]( int&& v ) {
            first_consumed = v;
            entered.store( true );
            while ( !release.load() )
                std::this_thread::yield();
        } );
    } );
    while ( !entered.load() )
        std::this_thread::yield();

    int  second_consumed = 0;
    bool second_popped   = q.consume_one( [ & ]( int&& v ) {
        second_consumed = v;
    } );

    std::atomic< bool > push_started { false };
    auto                producer = std::async( std::launch::async, [ & ] {
        push_started.store( true );
        return q.push( 3 );
    } );
    while ( !push_started.load() )
        std::this_thread::yield();

    const bool returned_before_release = producer.wait_for( std::chrono::milliseconds( 100 ) )
                                         != std::future_status::timeout;

    release.store( true );
    consumer.join();
    const bool third_pushed = producer.get();

    BOOST_TEST_REQUIRE( first_consumed == 1 );
    BOOST_TEST_REQUIRE( second_popped );
    BOOST_TEST_REQUIRE( second_consumed == 2 );
    BOOST_TEST_REQUIRE( !returned_before_release );
    BOOST_TEST_REQUIRE( third_pushed );

    int out = 0;
    BOOST_TEST_REQUIRE( q.pop( out ) );
    BOOST_TEST_REQUIRE( out == 3 );
    BOOST_TEST_REQUIRE( !q.pop( out ) );
    BOOST_TEST_REQUIRE( q.empty() );
}

BOOST_AUTO_TEST_CASE( mpsc_untagged_empty_pop_still_fails )
{
    bounded_ticket_queue< int, single_consumer< true > > q( 4 );

    int out = 0;
    BOOST_TEST_REQUIRE( !q.pop( out ) );

    BOOST_TEST_REQUIRE( q.push( 1 ) );
    BOOST_TEST_REQUIRE( q.pop( out ) );
    BOOST_TEST_REQUIRE( out == 1 );
    BOOST_TEST_REQUIRE( !q.pop( out ) );
    BOOST_TEST_REQUIRE( q.empty() );
}

BOOST_AUTO_TEST_CASE( spmc_untagged_full_push_still_fails )
{
    bounded_ticket_queue< int, single_producer< true > > q( 2 );

    BOOST_TEST_REQUIRE( q.push( 1 ) );
    BOOST_TEST_REQUIRE( q.push( 2 ) );
    BOOST_TEST_REQUIRE( !q.push( 3 ) );
    BOOST_TEST_REQUIRE( !q.push( allow_spurious_failure, 3 ) );

    int out = 0;
    BOOST_TEST_REQUIRE( q.pop( out ) );
    BOOST_TEST_REQUIRE( out == 1 );
    BOOST_TEST_REQUIRE( q.push( 3 ) );
    BOOST_TEST_REQUIRE( q.pop( out ) );
    BOOST_TEST_REQUIRE( out == 2 );
    BOOST_TEST_REQUIRE( q.pop( out ) );
    BOOST_TEST_REQUIRE( out == 3 );
    BOOST_TEST_REQUIRE( !q.pop( out ) );
    BOOST_TEST_REQUIRE( q.empty() );
}
