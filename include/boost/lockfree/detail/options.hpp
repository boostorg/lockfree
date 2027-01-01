// boost lockfree
//
// Copyright (C) 2011, 2016 Tim Blechmann
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_LOCKFREE_DETAIL_OPTIONS_HPP
#define BOOST_LOCKFREE_DETAIL_OPTIONS_HPP

#include <boost/align/aligned_allocator.hpp>
#include <boost/lockfree/detail/prefix.hpp>
#include <boost/lockfree/policies.hpp>

#include <cstddef>
#include <memory>
#include <type_traits>

namespace boost { namespace lockfree { namespace detail {

//----------------------------------------------------------------------------------------------------------------------

/** Pack of policy options, as passed to a data structure via its template arguments. */
template < class... Options >
struct options
{};

//----------------------------------------------------------------------------------------------------------------------

/** Extracts the value of a bool policy (e.g. freelist<true>) or returns \c Default if it is not present. */
template < template < bool > class Policy, bool Default, class Options >
struct bool_option : std::integral_constant< bool, Default >
{};

template < template < bool > class Policy, bool Default, bool Value, class... Rest >
struct bool_option< Policy, Default, options< Policy< Value >, Rest... > > : std::integral_constant< bool, Value >
{};

template < template < bool > class Policy, bool Default, class Other, class... Rest >
struct bool_option< Policy, Default, options< Other, Rest... > > : bool_option< Policy, Default, options< Rest... > >
{};

//----------------------------------------------------------------------------------------------------------------------

struct no_such_option
{};

/** Extracts the type of a type policy (e.g. allocator<A>) or returns \c Default if it is not present. */
template < template < class > class Policy, class Default, class Options >
struct type_option
{
    using type = Default;
};

template < template < class > class Policy, class Default, class T, class... Rest >
struct type_option< Policy, Default, options< Policy< T >, Rest... > >
{
    using type = T;
};

template < template < class > class Policy, class Default, class Other, class... Rest >
struct type_option< Policy, Default, options< Other, Rest... > > : type_option< Policy, Default, options< Rest... > >
{};

//----------------------------------------------------------------------------------------------------------------------

/** Extracts the value of a capacity<N> policy, if present. */
template < class Options >
struct capacity_option
{
    static constexpr bool        has_capacity = false;
    static constexpr std::size_t capacity     = 0;
};

template < std::size_t Size, class... Rest >
struct capacity_option< options< capacity< Size >, Rest... > >
{
    static constexpr bool        has_capacity = true;
    static constexpr std::size_t capacity     = Size;
};

template < class Other, class... Rest >
struct capacity_option< options< Other, Rest... > > : capacity_option< options< Rest... > >
{};

//----------------------------------------------------------------------------------------------------------------------

template < typename bound_args >
struct extract_capacity : capacity_option< bound_args >
{};

//----------------------------------------------------------------------------------------------------------------------

template < typename bound_args, typename T >
struct extract_allocator
{
    using default_allocator = boost::alignment::aligned_allocator< T, cacheline_bytes >;
    using allocator_arg     = typename type_option< ::boost::lockfree::allocator, no_such_option, bound_args >::type;

    static constexpr bool has_allocator = !std::is_same< allocator_arg, no_such_option >::value;
    using allocator_t                   = std::conditional_t< has_allocator, allocator_arg, default_allocator >;

    using type = typename std::allocator_traits< allocator_t >::template rebind_alloc< T >;
};

template < typename bound_args, typename T >
using extract_allocator_t = typename extract_allocator< bound_args, T >::type;

//----------------------------------------------------------------------------------------------------------------------

template < typename bound_args, bool default_ = false >
using extract_fixed_sized = bool_option< ::boost::lockfree::fixed_sized, default_, bound_args >;

template < typename bound_args, bool default_ = false >
using extract_allow_multiple_reads = bool_option< ::boost::lockfree::allow_multiple_reads, default_, bound_args >;

template < typename bound_args, bool default_ = false >
using extract_freelist = bool_option< ::boost::lockfree::freelist, default_, bound_args >;

template < typename bound_args, bool default_ = false >
using extract_single_producer = bool_option< ::boost::lockfree::single_producer, default_, bound_args >;

template < typename bound_args, bool default_ = false >
using extract_single_consumer = bool_option< ::boost::lockfree::single_consumer, default_, bound_args >;

//----------------------------------------------------------------------------------------------------------------------

}}} // namespace boost::lockfree::detail

#endif /* BOOST_LOCKFREE_DETAIL_OPTIONS_HPP */
