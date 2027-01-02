//  Copyright (C) 2027 Tim Blechmann
//
//  Distributed under the Boost Software License, Version 1.0. (See
//  accompanying file LICENSE_1_0.txt or copy at
//  http://www.boost.org/LICENSE_1_0.txt)

// Recycles few nodes between many threads. Mainly useful when built with -fsanitize=thread, compare
// https://github.com/boostorg/lockfree/issues/78

#include <boost/lockfree/queue.hpp>

#define BOOST_TEST_MAIN
#ifdef BOOST_LOCKFREE_INCLUDE_TESTS
#    include <boost/test/included/unit_test.hpp>
#else
#    include <boost/test/unit_test.hpp>
#endif

#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

namespace {

struct large_payload
{
    large_payload() = default;
    explicit large_payload( int i ) :
        a( i ),
        b( i ),
        c( i )
    {}

    // does not match any pushed value, if the payload is torn
    explicit operator std::int64_t() const
    {
        return ( a == b && b == c ) ? a : -1000000;
    }

    std::int64_t a, b, c;
};

template < typename PopType, typename Queue >
void run_race_test( Queue& q )
{
    using value_type = typename Queue::value_type;

    constexpr int thread_count = 4;
    constexpr int iterations   = 20000;

    std::atomic< std::int64_t > pushed { 0 };
    std::atomic< std::int64_t > popped { 0 };

    std::vector< std::thread > threads;
    for ( int t = 0; t != thread_count; ++t ) {
        threads.emplace_back( [ & ] {
            std::int64_t local_pushed = 0;
            std::int64_t local_popped = 0;
            for ( int i = 0; i != iterations; ++i ) {
                const value_type in = static_cast< value_type >( i % 100 + 1 );
                if ( q.bounded_push( in ) )
                    local_pushed += static_cast< std::int64_t >( in );

                PopType out;
                if ( q.pop( out ) )
                    local_popped += static_cast< std::int64_t >( out );
            }
            pushed += local_pushed;
            popped += local_popped;
        } );
    }

    for ( std::thread& thread : threads )
        thread.join();

    for ( PopType out; q.pop( out ); )
        popped += static_cast< std::int64_t >( out );

    BOOST_TEST( pushed.load() == popped.load() );
}

} // namespace

BOOST_AUTO_TEST_CASE( queue_race_test_node_based )
{
    boost::lockfree::queue< long > q( 8 );
    run_race_test< long >( q );
}

BOOST_AUTO_TEST_CASE( queue_race_test_fixed_sized )
{
    boost::lockfree::queue< long, boost::lockfree::fixed_sized< true > > q( 8 );
    run_race_test< long >( q );
}

BOOST_AUTO_TEST_CASE( queue_race_test_capacity )
{
    boost::lockfree::queue< long, boost::lockfree::capacity< 8 > > q;
    run_race_test< long >( q );
}

BOOST_AUTO_TEST_CASE( queue_race_test_small_payload )
{
    boost::lockfree::queue< unsigned char, boost::lockfree::capacity< 8 > > q;
    run_race_test< unsigned char >( q );
}

BOOST_AUTO_TEST_CASE( queue_race_test_large_payload )
{
    boost::lockfree::queue< large_payload > q( 8 );
    run_race_test< large_payload >( q );
}

BOOST_AUTO_TEST_CASE( queue_race_test_converting_pop )
{
    boost::lockfree::queue< int > q( 8 );
    run_race_test< large_payload >( q );
}
