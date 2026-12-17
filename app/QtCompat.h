#pragma once

#include <QtGlobal>
#if defined(_MSC_VER) && _MSC_VER >= 1950 && QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
// Qt 5.14 uses stdext iterators removed in VS 2026. Use Qt's pointer fallback.
#undef QT_MAKE_CHECKED_ARRAY_ITERATOR
#undef QT_MAKE_UNCHECKED_ARRAY_ITERATOR
#define QT_MAKE_CHECKED_ARRAY_ITERATOR(x, n) (x)
#define QT_MAKE_UNCHECKED_ARRAY_ITERATOR(x) (x)
#endif
