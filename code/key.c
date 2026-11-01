#include "key.h"

/* binarySearch_fun : 1 */
/* Plain binary search over A[0..n-1], sorted and without sentinels.
   Returns the largest position a such that A[a] <= f, or n when f is
   smaller than every element (or n is 0). */
uint32_t binarySearch(key f, array A, uint32_t n)
{
  uint32_t a = 0;
  uint32_t b = n;
  while(a < b){ /* A[0..a-1] <= f < A[b..n-1] */
    uint32_t k = a+(b-a)/2; /* middle point, avoids overflow */
    if(0 < Ecmp(&A[k], f)) b = k;
    else                   a = k+1;
  }
  return (0 == a) ? n : a-1;
}
/* binarySearch_fun : 0 */

/* binarySearchM_fun : 1 */
/* Binary search over an array of the 0BST, i.e., with marker groups.
   A marker at position k stands for the key stored at position k+1, which
   always exists because markers are never consecutive and A[n] is
   SentinelT. Returns the largest position a holding a key, not a marker,
   such that A[a] <= f, or n if there is no such position. */
uint32_t binarySearchM(key f, array A, uint32_t n)
{
  uint32_t a = 0;
  uint32_t b = n;
  while(a < b){
    uint32_t k = a+(b-a)/2;
    uint32_t j = isMarker(&A[k]) ? k+1 : k; /* effective key of k */
    if(0 < Ecmp(&A[j], f)) b = k;
    else                   a = k+1;
  }
  return (0 == a) ? n : a-1;
}
/* binarySearchM_fun : 0 */
