/*
 * Copyright (C) 2007 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef ANDROID_UI_REGION_H
#define ANDROID_UI_REGION_H

#include <stdint.h>
#include <sys/types.h>
#include <ostream>

#include <ui/Rect.h>
#include <utils/Flattenable.h>

#include <android-base/macros.h>

#include "FatVector.h"

#include <stdlib.h>

#include <string>

namespace android {
// ---------------------------------------------------------------------------

// A7-ABI-compatible storage for Region.
//
// The pre-Treble Mali blob (libGLES_mali.so, nicklaus) heap-allocates
// android::Region with its own operator new(sizeof(A7 Region)) == 20 bytes,
// constructs it through our exported Region::Region(), and directly reads the
// A7 VectorImpl field offsets: [this+4] = Rect* array, [this+8] = element
// count (last element = bounds). FatVector does not match that layout and is
// far larger than 20 bytes, which crashed every process loading the blob.
// This container reproduces the exact A7 field offsets while remaining a
// simple heap vector. Public data members are intentional: layout is frozen.
class RegionRects {
public:
    typedef Rect* iterator;
    typedef const Rect* const_iterator;

    RegionRects() = default;
    ~RegionRects() { free(mData); }

    RegionRects(const RegionRects&) = delete;
    RegionRects& operator=(const RegionRects&) = delete;

    size_t size() const { return mCount; }
    bool empty() const { return mCount == 0; }

    Rect* data() { return mData; }
    const Rect* data() const { return mData; }

    iterator begin() { return mData; }
    const_iterator begin() const { return mData; }
    iterator end() { return mData + mCount; }
    const_iterator end() const { return mData + mCount; }

    Rect& operator[](size_t i) { return mData[i]; }
    const Rect& operator[](size_t i) const { return mData[i]; }

    Rect& front() { return mData[0]; }
    const Rect& front() const { return mData[0]; }
    Rect& back() { return mData[mCount - 1]; }
    const Rect& back() const { return mData[mCount - 1]; }

    void clear() { mCount = 0; }

    void push_back(const Rect& r) {
        if (mCount == mCapacity) grow(mCapacity ? mCapacity * 2 : 4);
        mData[mCount++] = r;
    }

    iterator insert(iterator pos, const Rect& r) {
        size_t idx = mData ? static_cast<size_t>(pos - mData) : 0;
        if (mCount == mCapacity) grow(mCapacity ? mCapacity * 2 : 4);
        for (size_t i = mCount; i > idx; i--) mData[i] = mData[i - 1];
        mData[idx] = r;
        mCount++;
        return mData + idx;
    }

    iterator insert(iterator pos, const Rect* first, const Rect* last) {
        size_t n = static_cast<size_t>(last - first);
        if (n == 0) return pos;
        size_t idx = mData ? static_cast<size_t>(pos - mData) : 0;
        if (mCount + n > mCapacity) {
            size_t want = mCount + n;
            size_t next = mCapacity ? mCapacity * 2 : 4;
            grow(want > next ? want : next);
        }
        for (size_t i = mCount; i > idx; i--) mData[i + n - 1] = mData[i - 1];
        for (size_t i = 0; i < n; i++) mData[idx + i] = first[i];
        mCount += n;
        return mData + idx;
    }

    // Layout frozen to A7 VectorImpl: do not reorder or insert fields.
    uintptr_t mUnused = 0;   // +0  (A7: VectorImpl vptr; blob never reads it)
    Rect* mData = nullptr;   // +4  (A7: array pointer)
    size_t mCount = 0;       // +8  (A7: element count, last = bounds)
    size_t mCapacity = 0;    // +12 (A7: mItemSize; unused by blob)

private:
    void grow(size_t want) {
        mData = static_cast<Rect*>(realloc(mData, want * sizeof(Rect)));
        mCapacity = want;
    }
};

static_assert(sizeof(RegionRects) == 16, "RegionRects must stay within A7 Region (20 bytes)");
static_assert(offsetof(RegionRects, mData) == 4, "A7 blob ABI: array at +4");
static_assert(offsetof(RegionRects, mCount) == 8, "A7 blob ABI: count at +8");

class Region : public LightFlattenable<Region>
{
public:
    static const Region INVALID_REGION;

                        Region();
                        Region(const Region& rhs);
    explicit            Region(const Rect& rhs);
                        ~Region();

    static  Region      createTJunctionFreeRegion(const Region& r);

        Region& operator = (const Region& rhs);

    inline  bool        isEmpty() const     { return getBounds().isEmpty(); }
    inline  bool        isRect() const      { return mStorage.size() == 1; }

    inline  Rect        getBounds() const   { return mStorage[mStorage.size() - 1]; }
    inline  Rect        bounds() const      { return getBounds(); }

            bool        contains(const Point& point) const;
            bool        contains(int x, int y) const;

            // the region becomes its bounds
            Region&     makeBoundsSelf();

            void        clear();
            void        set(const Rect& r);
            void        set(int32_t w, int32_t h);
            void        set(uint32_t w, uint32_t h);

            Region&     orSelf(const Rect& rhs);
            Region&     xorSelf(const Rect& rhs);
            Region&     andSelf(const Rect& rhs);
            Region&     subtractSelf(const Rect& rhs);

            // boolean operators, applied on this
            Region&     orSelf(const Region& rhs);
            Region&     xorSelf(const Region& rhs);
            Region&     andSelf(const Region& rhs);
            Region&     subtractSelf(const Region& rhs);

            // boolean operators
    const   Region      merge(const Rect& rhs) const;
    const   Region      mergeExclusive(const Rect& rhs) const;
    const   Region      intersect(const Rect& rhs) const;
    const   Region      subtract(const Rect& rhs) const;

            // boolean operators
    const   Region      merge(const Region& rhs) const;
    const   Region      mergeExclusive(const Region& rhs) const;
    const   Region      intersect(const Region& rhs) const;
    const   Region      subtract(const Region& rhs) const;

            // these translate rhs first
            Region&     translateSelf(int dx, int dy);
            Region&     scaleSelf(float sx, float sy);
            Region&     orSelf(const Region& rhs, int dx, int dy);
            Region&     xorSelf(const Region& rhs, int dx, int dy);
            Region&     andSelf(const Region& rhs, int dx, int dy);
            Region&     subtractSelf(const Region& rhs, int dx, int dy);


            // these translate rhs first
    const   Region      translate(int dx, int dy) const WARN_UNUSED;
    const   Region      merge(const Region& rhs, int dx, int dy) const WARN_UNUSED;
    const   Region      mergeExclusive(const Region& rhs, int dx, int dy) const WARN_UNUSED;
    const   Region      intersect(const Region& rhs, int dx, int dy) const WARN_UNUSED;
    const   Region      subtract(const Region& rhs, int dx, int dy) const WARN_UNUSED;

    // convenience operators overloads
    inline  const Region      operator | (const Region& rhs) const;
    inline  const Region      operator ^ (const Region& rhs) const;
    inline  const Region      operator & (const Region& rhs) const;
    inline  const Region      operator - (const Region& rhs) const;
    inline  const Region      operator + (const Point& pt) const;

    inline  Region&     operator |= (const Region& rhs);
    inline  Region&     operator ^= (const Region& rhs);
    inline  Region&     operator &= (const Region& rhs);
    inline  Region&     operator -= (const Region& rhs);
    inline  Region&     operator += (const Point& pt);


    // returns true if the regions share the same underlying storage
    bool isTriviallyEqual(const Region& region) const;

    // returns true if the regions consist of the same rectangle sequence
    bool hasSameRects(const Region& region) const;

    /* various ways to access the rectangle list */


    // STL-like iterators
    typedef Rect const* const_iterator;
    const_iterator begin() const;
    const_iterator end() const;

    // returns an array of rect which has the same life-time has this
    // Region object.
    Rect const* getArray(size_t* count) const;

    /* no user serviceable parts here... */

            // add a rectangle to the internal list. This rectangle must
            // be sorted in Y and X and must not make the region invalid.
            void        addRectUnchecked(int l, int t, int r, int b);

    inline  bool        isFixedSize() const { return false; }
            size_t      getFlattenedSize() const;
            status_t    flatten(void* buffer, size_t size) const;
            status_t    unflatten(void const* buffer, size_t size);

            void        dump(std::string& out, const char* what, uint32_t flags=0) const;
            void        dump(const char* what, uint32_t flags=0) const;

private:
    class rasterizer;
    friend class rasterizer;

    Region& operationSelf(const Rect& r, uint32_t op);
    Region& operationSelf(const Region& r, uint32_t op);
    Region& operationSelf(const Region& r, int dx, int dy, uint32_t op);
    const Region operation(const Rect& rhs, uint32_t op) const;
    const Region operation(const Region& rhs, uint32_t op) const;
    const Region operation(const Region& rhs, int dx, int dy, uint32_t op) const;

    static void boolean_operation(uint32_t op, Region& dst,
            const Region& lhs, const Region& rhs, int dx, int dy);
    static void boolean_operation(uint32_t op, Region& dst,
            const Region& lhs, const Rect& rhs, int dx, int dy);

    static void boolean_operation(uint32_t op, Region& dst,
            const Region& lhs, const Region& rhs);
    static void boolean_operation(uint32_t op, Region& dst,
            const Region& lhs, const Rect& rhs);

    static void translate(Region& reg, int dx, int dy);
    static void translate(Region& dst, const Region& reg, int dx, int dy);

    static bool validate(const Region& reg,
            const char* name, bool silent = false);

    // mStorage is a (manually) sorted array of Rects describing the region
    // with an extra Rect as the last element which is set to the
    // bounds of the region. However, if the region is
    // a simple Rect then mStorage contains only that rect.
    RegionRects mStorage;
};


const Region Region::operator | (const Region& rhs) const {
    return merge(rhs);
}
const Region Region::operator ^ (const Region& rhs) const {
    return mergeExclusive(rhs);
}
const Region Region::operator & (const Region& rhs) const {
    return intersect(rhs);
}
const Region Region::operator - (const Region& rhs) const {
    return subtract(rhs);
}
const Region Region::operator + (const Point& pt) const {
    return translate(pt.x, pt.y);
}


Region& Region::operator |= (const Region& rhs) {
    return orSelf(rhs);
}
Region& Region::operator ^= (const Region& rhs) {
    return xorSelf(rhs);
}
Region& Region::operator &= (const Region& rhs) {
    return andSelf(rhs);
}
Region& Region::operator -= (const Region& rhs) {
    return subtractSelf(rhs);
}
Region& Region::operator += (const Point& pt) {
    return translateSelf(pt.x, pt.y);
}

// Defining PrintTo helps with Google Tests.
static inline void PrintTo(const Region& region, ::std::ostream* os) {
    Region::const_iterator head = region.begin();
    Region::const_iterator const tail = region.end();
    bool first = true;
    while (head != tail) {
        *os << (first ? "Region(" : ", ");
        PrintTo(*head, os);
        head++;
        first = false;
    }
    *os << ")";
}

// ---------------------------------------------------------------------------
}; // namespace android

#endif // ANDROID_UI_REGION_H
