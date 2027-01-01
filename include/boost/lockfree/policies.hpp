// boost lockfree
//
// Copyright (C) 2011 Tim Blechmann
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_LOCKFREE_POLICIES_HPP_INCLUDED
#define BOOST_LOCKFREE_POLICIES_HPP_INCLUDED

#include <boost/config.hpp>
#ifdef BOOST_HAS_PRAGMA_ONCE
#    pragma once
#endif

#include <cstddef>

namespace boost { namespace lockfree {

/** Configures a data structure as \b fixed-sized.
 *
 *  The internal nodes are stored inside an array and they are addressed by array indexing. This limits the possible
 * size of the queue to the number of elements that can be addressed by the index type (usually 2**16-2), but on
 * platforms that lack double-width compare-and-exchange instructions, this is the best way to achieve lock-freedom.
 * This implies that a data structure is bounded.
 * */
template < bool IsFixedSized >
struct fixed_sized
{};

/** Sets the \b capacity of a data structure at compile-time.
 *
 * This implies that a data structure is bounded and fixed-sized.
 * */
template < std::size_t Size >
struct capacity
{};

/** Defines the \b allocator type of a data structure.
 * */
template < class Alloc >
struct allocator
{};

/** Configures the spsc_value to consume the value multiple times
 *
 * Caveats:
 * * one cannot move the value out
 * */
template < bool AllowMultipleReads >
struct allow_multiple_reads
{};

/** Configures the mpmc_queue to use a freelist.
 *
 * The mpmc_queue can be configured to use a freelist for memory management.
 *
 * */
template < bool UseFreelist >
struct freelist
{};

/** Configures a data structure for \b single-producer usage.
 *
 *  When set to true, the push operation does not use a CAS and is
 *  wait-free. Only one thread may call push concurrently.
 * */
template < bool IsSingleProducer >
struct single_producer
{};

/** Configures a data structure for \b single-consumer usage.
 *
 *  When set to true, the pop operation does not use a CAS and is
 *  wait-free. Only one thread may call pop concurrently.
 * */
template < bool IsSingleConsumer >
struct single_consumer
{};

}} // namespace boost::lockfree

#endif /* BOOST_LOCKFREE_POLICIES_HPP_INCLUDED */
