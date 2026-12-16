//  tagged pointer, for aba prevention
//
//  Copyright (C) 2008, 2009, 2016 Tim Blechmann, based on code by Cory Nelson
//
//  Distributed under the Boost Software License, Version 1.0. (See
//  accompanying file LICENSE_1_0.txt or copy at
//  http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_LOCKFREE_TAGGED_PTR_PTRCOMPRESSION_HPP_INCLUDED
#define BOOST_LOCKFREE_TAGGED_PTR_PTRCOMPRESSION_HPP_INCLUDED

#include <cstdint>
#include <limits>

#include <boost/assert.hpp>

namespace boost { namespace lockfree { namespace detail {

template < class T >
class tagged_ptr_compressed
{
    typedef std::uint64_t compressed_ptr_t;

public:
    typedef std::uint16_t tag_t;

private:
    static constexpr unsigned         tag_shift = 48;
    static constexpr compressed_ptr_t ptr_mask  = compressed_ptr_t( 0xffffffffffffULL ); // (1ULL << 48) - 1

    static T* extract_ptr( compressed_ptr_t i )
    {
        return reinterpret_cast< T* >( static_cast< std::uintptr_t >( i & ptr_mask ) );
    }

    static tag_t extract_tag( compressed_ptr_t i )
    {
        return static_cast< tag_t >( i >> tag_shift );
    }

    static compressed_ptr_t pack_ptr( T* ptr, tag_t tag )
    {
        const compressed_ptr_t address = static_cast< compressed_ptr_t >( reinterpret_cast< std::uintptr_t >( ptr ) );
        BOOST_ASSERT_MSG( ( address & ~ptr_mask ) == 0,
                          "boost.lockfree: pointer does not fit into 48 bits; "
                          "disable pointer compression for this process" );
        return ( address & ptr_mask ) | ( static_cast< compressed_ptr_t >( tag ) << tag_shift );
    }

public:
    /** uninitialized constructor */
    tagged_ptr_compressed( void ) noexcept //: ptr(0), tag(0)
    {}

    /** copy constructor */
    tagged_ptr_compressed( tagged_ptr_compressed const& p ) = default;

    explicit tagged_ptr_compressed( T* p, tag_t t = 0 ) :
        ptr( pack_ptr( p, t ) )
    {}

    /** unsafe set operation */
    /* @{ */
    tagged_ptr_compressed& operator=( tagged_ptr_compressed const& p ) = default;

    void set( T* p, tag_t t )
    {
        ptr = pack_ptr( p, t );
    }
    /* @} */

    /** comparing semantics */
    /* @{ */
    bool operator==( volatile tagged_ptr_compressed const& p ) volatile const
    {
        return ( ptr == p.ptr );
    }

    bool operator!=( volatile tagged_ptr_compressed const& p ) volatile const
    {
        return !operator==( p );
    }
    /* @} */

    /** pointer access */
    /* @{ */
    T* get_ptr() const
    {
        return extract_ptr( ptr );
    }

    void set_ptr( T* p )
    {
        tag_t tag = get_tag();
        ptr       = pack_ptr( p, tag );
    }
    /* @} */

    /** tag access */
    /* @{ */
    tag_t get_tag() const
    {
        return extract_tag( ptr );
    }

    tag_t get_next_tag() const
    {
        tag_t next = ( get_tag() + 1u ) & ( std::numeric_limits< tag_t >::max )();
        return next;
    }

    void set_tag( tag_t t )
    {
        T* p = get_ptr();
        ptr  = pack_ptr( p, t );
    }
    /* @} */

    /** smart pointer support  */
    /* @{ */
    T& operator*() const
    {
        return *get_ptr();
    }

    T* operator->() const
    {
        return get_ptr();
    }

    operator bool( void ) const
    {
        return get_ptr() != 0;
    }
    /* @} */

protected:
    compressed_ptr_t ptr;
};

}}} // namespace boost::lockfree::detail

#endif /* BOOST_LOCKFREE_TAGGED_PTR_PTRCOMPRESSION_HPP_INCLUDED */
