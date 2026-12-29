/*
 * Copyright (c) 2021-2026 Piotr Stolarz
 * OneWireNg: Arduino 1-wire service library
 *
 * Distributed under the 2-clause BSD License (the License)
 * see accompanying file LICENSE for details.
 *
 * This software is distributed WITHOUT ANY WARRANTY; without even the
 * implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the License for more information.
 */

#ifndef OWNG_PLACEHOLDER
#define OWNG_PLACEHOLDER
/**
 * Simple placeholder template with automatic conversion to a reference or a
 * pointer of the stored object. Overloaded @c operator&() and @c operator*()
 * allow to retrieve casted address and a reference to the stored object.
 * @c operator->() enables accessing placeholded object's members.
 */

#include <stdint.h>
#include <string.h>  /* memset */
#include "platform/Platform_New.h"

namespace detail {

template<class T, uint8_t B = 0, bool Init = false>
class Placeholder
{
public:
    T *operator&() {
        return reinterpret_cast<T*>(m_buf);
    }

    T& operator*() {
        return *operator&();
    }

    T *operator->() {
        return operator&();
    }

    operator T*() {
        return operator&();
    }

    operator T&() {
        return *operator&();
    }

protected:
    ALLOC_ALIGNED uint8_t m_buf[sizeof(T)];
};

template<class T, uint8_t B>
class Placeholder<T, B, true>: public Placeholder<T, B, false>
{
public:
    Placeholder() {
        memset(this->m_buf, B, sizeof(this->m_buf));
    }
};

} /* namespace detail */

/**
 * Uninitialized placeholder - placeholder's memory not initialized.
 */
template<class T>
struct Placeholder: ::detail::Placeholder<T> {};

/**
 * Initialized placeholder - placeholder's memory filled by @c B (0 by default).
 */
template<class T, uint8_t B = 0>
struct PlaceholderInit: ::detail::Placeholder<T, B, true> {};

#endif /* OWNG_PLACEHOLDER */
