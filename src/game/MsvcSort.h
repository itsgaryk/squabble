#pragma once
// std::sort as shipped with the Xbox 360 compiler's C++ library (MSVC 2010
// era introsort). Quarrel sorts candidate words with std::sort and then picks
// an element by index, and std::sort is not stable, so the order of words with
// equal keys is part of the game's behaviour. This header reproduces the
// algorithm (median-of-nine partition into a "fat" equal range, insertion sort
// for 32 or fewer elements, heap sort once the depth budget runs out) so
// equal keys land where they landed on the console. The original instantiation
// for the word lists is at 0x821a8528 (_Sort), 0x821a7420 (_Unguarded_partition)
// and 0x821a71a8 (_Insertion_sort).
#include <algorithm>
#include <cstddef>
#include <iterator>
#include <utility>

namespace game::msvc {

namespace detail {

constexpr std::ptrdiff_t kInsertionSortMax = 32;

template <class It, class Pred>
void Med3(It first, It mid, It last, Pred& pred) {
    if (pred(*mid, *first)) std::iter_swap(mid, first);
    if (pred(*last, *mid)) std::iter_swap(last, mid);
    if (pred(*mid, *first)) std::iter_swap(mid, first);
}

template <class It, class Pred>
void Median(It first, It mid, It last, Pred& pred) {
    if (40 < last - first) {
        std::ptrdiff_t step = (last - first + 1) / 8;
        Med3(first, first + step, first + 2 * step, pred);
        Med3(mid - step, mid, mid + step, pred);
        Med3(last - 2 * step, last - step, last, pred);
        Med3(first + step, mid, last - step, pred);
    } else {
        Med3(first, mid, last, pred);
    }
}

template <class It, class Pred>
std::pair<It, It> UnguardedPartition(It first, It last, Pred& pred) {
    It mid = first + (last - first) / 2;
    Median(first, mid, last - 1, pred);
    It pfirst = mid;
    It plast = pfirst + 1;

    while (first < pfirst && !pred(*(pfirst - 1), *pfirst) && !pred(*pfirst, *(pfirst - 1)))
        --pfirst;
    while (plast < last && !pred(*plast, *pfirst) && !pred(*pfirst, *plast))
        ++plast;

    It gfirst = plast;
    It glast = pfirst;

    for (;;) {
        for (; gfirst < last; ++gfirst) {
            if (pred(*pfirst, *gfirst)) {
            } else if (pred(*gfirst, *pfirst)) {
                break;
            } else {
                std::iter_swap(plast++, gfirst);
            }
        }
        for (; first < glast; --glast) {
            if (pred(*(glast - 1), *pfirst)) {
            } else if (pred(*pfirst, *(glast - 1))) {
                break;
            } else {
                std::iter_swap(--pfirst, glast - 1);
            }
        }
        if (glast == first && gfirst == last) return {pfirst, plast};

        if (glast == first) {
            if (plast != gfirst) std::iter_swap(pfirst, plast);
            ++plast;
            std::iter_swap(pfirst++, gfirst++);
        } else if (gfirst == last) {
            if (--glast != --pfirst) std::iter_swap(glast, pfirst);
            std::iter_swap(pfirst, --plast);
        } else {
            std::iter_swap(gfirst++, --glast);
        }
    }
}

template <class It, class Pred>
void InsertionSort(It first, It last, Pred& pred) {
    using T = typename std::iterator_traits<It>::value_type;
    if (first == last) return;
    for (It next = first; ++next != last;) {
        T val = std::move(*next);
        if (pred(val, *first)) {
            std::move_backward(first, next, next + 1);
            *first = std::move(val);
        } else {
            It first1 = next;
            for (It first2 = first1; pred(val, *--first2); first1 = first2)
                *first1 = std::move(*first2);
            *first1 = std::move(val);
        }
    }
}

template <class It, class Pred>
void AdjustHeap(It first, std::ptrdiff_t hole, std::ptrdiff_t bottom,
                typename std::iterator_traits<It>::value_type&& val, Pred& pred) {
    std::ptrdiff_t top = hole;
    std::ptrdiff_t idx = 2 * hole + 2;
    for (; idx < bottom; idx = 2 * idx + 2) {
        if (pred(*(first + idx), *(first + (idx - 1)))) --idx;
        *(first + hole) = std::move(*(first + idx));
        hole = idx;
    }
    if (idx == bottom) {
        *(first + hole) = std::move(*(first + (bottom - 1)));
        hole = bottom - 1;
    }
    // push the value back up
    for (idx = (hole - 1) / 2; top < hole && pred(*(first + idx), val); idx = (hole - 1) / 2) {
        *(first + hole) = std::move(*(first + idx));
        hole = idx;
    }
    *(first + hole) = std::move(val);
}

template <class It, class Pred>
void MakeHeap(It first, It last, Pred& pred) {
    using T = typename std::iterator_traits<It>::value_type;
    std::ptrdiff_t bottom = last - first;
    for (std::ptrdiff_t hole = bottom / 2; 0 < hole;) {
        --hole;
        T val = std::move(*(first + hole));
        AdjustHeap(first, hole, bottom, std::move(val), pred);
    }
}

template <class It, class Pred>
void SortHeap(It first, It last, Pred& pred) {
    using T = typename std::iterator_traits<It>::value_type;
    for (; 1 < last - first; --last) {
        T val = std::move(*(last - 1));
        *(last - 1) = std::move(*first);
        AdjustHeap(first, 0, (last - 1) - first, std::move(val), pred);
    }
}

template <class It, class Pred>
void Sort(It first, It last, std::ptrdiff_t ideal, Pred& pred) {
    std::ptrdiff_t count;
    for (; kInsertionSortMax < (count = last - first) && 0 < ideal;) {
        std::pair<It, It> mid = UnguardedPartition(first, last, pred);
        ideal /= 2, ideal += ideal / 2;
        if (mid.first - first < last - mid.second) {
            Sort(first, mid.first, ideal, pred);
            first = mid.second;
        } else {
            Sort(mid.second, last, ideal, pred);
            last = mid.first;
        }
    }
    if (kInsertionSortMax < count) {
        MakeHeap(first, last, pred);
        SortHeap(first, last, pred);
    } else if (1 < count) {
        InsertionSort(first, last, pred);
    }
}

}  // namespace detail

// Drop-in replacement for std::sort(first, last, pred) with the console's
// ordering of equivalent elements.
template <class It, class Pred>
void Sort(It first, It last, Pred pred) {
    detail::Sort(first, last, last - first, pred);
}

}  // namespace game::msvc
