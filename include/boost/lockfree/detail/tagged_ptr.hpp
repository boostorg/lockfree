//  tagged pointer, for aba prevention
//
//  Copyright (C) 2008, 2016 Tim Blechmann
//
//  Distributed under the Boost Software License, Version 1.0. (See
//  accompanying file LICENSE_1_0.txt or copy at
//  http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_LOCKFREE_TAGGED_PTR_HPP_INCLUDED
#define BOOST_LOCKFREE_TAGGED_PTR_HPP_INCLUDED

#include <type_traits>

#include <boost/predef.h>

#include <boost/lockfree/detail/prefix.hpp>
#include <boost/lockfree/detail/tagged_ptr_dcas.hpp>
#include <boost/lockfree/detail/tagged_ptr_ptrcompression.hpp>

namespace boost { namespace lockfree { namespace detail {

#ifdef __cpp_inline_variables
#    define inline_constexpr inline constexpr
#else
#    define inline_constexpr constexpr
#endif

// Compressed tagged_ptr stores its ABA tag in the upper 16 pointer bits.
// MTE, HWASan and Android heap tagging also store metadata there. Both are
// tagged pointers, but the tags occupy the same representation bits, so
// compression must not overwrite the platform's tags.
#if BOOST_PLAT_ANDROID || defined( __SANITIZE_HWADDRESS__ ) || defined( __ARM_FEATURE_MEMORY_TAGGING )
inline_constexpr bool platform_tags_pointer_bits = true;
#elif defined( __has_feature )
#    if __has_feature( hwaddress_sanitizer )
inline_constexpr bool platform_tags_pointer_bits = true;
#    else
inline_constexpr bool platform_tags_pointer_bits = false;
#    endif
#else
inline_constexpr bool platform_tags_pointer_bits = false;
#endif


// BOOST_LOCKFREE_USE_PTR_COMPRESSION: optional 0/1 override for tag/pointer compression
#if defined( BOOST_LOCKFREE_USE_PTR_COMPRESSION )
inline_constexpr bool use_ptr_compression = BOOST_LOCKFREE_USE_PTR_COMPRESSION != 0;
#else
// Compressed pointers reserve the upper 16 address bits for the ABA tag.
// They are only safe for 64-bit processes whose user virtual addresses fit
// in 48 bits and whose pointer representation has no platform metadata.
inline_constexpr bool use_ptr_compression = ( BOOST_ARCH_X86_64 || BOOST_ARCH_ARM >= BOOST_VERSION_NUMBER( 8, 0, 0 ) )
                                            && sizeof( void* ) == 8 && !platform_tags_pointer_bits;
#endif

template < class T >
using tagged_ptr = std::conditional_t< use_ptr_compression, tagged_ptr_compressed< T >, tagged_ptr_dcas< T > >;

}}} // namespace boost::lockfree::detail

#undef inline_constexpr

#endif /* BOOST_LOCKFREE_TAGGED_PTR_HPP_INCLUDED */
