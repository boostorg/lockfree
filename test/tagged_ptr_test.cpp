//  Copyright (C) 2011 Tim Blechmann
//
//  Distributed under the Boost Software License, Version 1.0. (See
//  accompanying file LICENSE_1_0.txt or copy at
//  http://www.boost.org/LICENSE_1_0.txt)

#include <cstdint>
#include <limits>
#include <type_traits>

#include <boost/lockfree/detail/tagged_ptr.hpp>

#define BOOST_TEST_MAIN
#ifdef BOOST_LOCKFREE_INCLUDE_TESTS
#    include <boost/test/included/unit_test.hpp>
#else
#    include <boost/test/unit_test.hpp>
#endif

namespace {

template < class TaggedPtr >
void test_tagged_ptr()
{
    int a( 1 ), b( 2 );

    typedef typename TaggedPtr::tag_t tag_t;
    const tag_t                       max_tag = ( std::numeric_limits< tag_t >::max )();

    {
        TaggedPtr i( &a, 0 );
        TaggedPtr j( &b, 1 );

        i = j;

        BOOST_TEST_REQUIRE( i.get_ptr() == &b );
        BOOST_TEST_REQUIRE( i.get_tag() == 1 );
    }

    {
        TaggedPtr i( &a, 0 );
        TaggedPtr j( i );

        BOOST_TEST_REQUIRE( i.get_ptr() == j.get_ptr() );
        BOOST_TEST_REQUIRE( i.get_tag() == j.get_tag() );
    }

    {
        TaggedPtr i( &a, 0 );
        BOOST_TEST_REQUIRE( i.get_tag() + 1 == i.get_next_tag() );
    }

    {
        TaggedPtr j( &a, max_tag );
        BOOST_TEST_REQUIRE( j.get_next_tag() == 0 );
    }

    {
        TaggedPtr j( &a, max_tag - 1 );
        BOOST_TEST_REQUIRE( j.get_next_tag() == max_tag );
    }

    {
        TaggedPtr i( &a, 3 );
        i.set_ptr( &b );
        BOOST_TEST_REQUIRE( i.get_ptr() == &b );
        BOOST_TEST_REQUIRE( i.get_tag() == 3 );

        i.set_tag( 5 );
        BOOST_TEST_REQUIRE( i.get_ptr() == &b );
        BOOST_TEST_REQUIRE( i.get_tag() == 5 );

        i.set( &a, 7 );
        BOOST_TEST_REQUIRE( i.get_ptr() == &a );
        BOOST_TEST_REQUIRE( i.get_tag() == 7 );
    }

    {
        TaggedPtr null( static_cast< int* >( nullptr ), 1 );
        BOOST_TEST_REQUIRE( !null );
        BOOST_TEST_REQUIRE( null.get_ptr() == nullptr );
    }
}

} // namespace

static_assert( sizeof( boost::lockfree::detail::tagged_ptr_compressed< int > ) == sizeof( std::uint64_t ),
               "compressed tagged pointers must fit into a 64-bit word" );
static_assert( sizeof( boost::lockfree::detail::tagged_ptr_dcas< int > ) == 2 * sizeof( void* ),
               "DCAS tagged pointers must fit into two words" );
static_assert( std::is_same< boost::lockfree::detail::tagged_ptr< int >,
                             std::conditional_t< boost::lockfree::detail::use_ptr_compression,
                                                 boost::lockfree::detail::tagged_ptr_compressed< int >,
                                                 boost::lockfree::detail::tagged_ptr_dcas< int > > >::value,
               "tagged_ptr must select the implementation matching use_ptr_compression" );

BOOST_AUTO_TEST_CASE( tagged_ptr_compressed_test )
{
    test_tagged_ptr< boost::lockfree::detail::tagged_ptr_compressed< int > >();
}

BOOST_AUTO_TEST_CASE( tagged_ptr_dcas_test )
{
    test_tagged_ptr< boost::lockfree::detail::tagged_ptr_dcas< int > >();
}

BOOST_AUTO_TEST_CASE( tagged_ptr_test )
{
    test_tagged_ptr< boost::lockfree::detail::tagged_ptr< int > >();
}
