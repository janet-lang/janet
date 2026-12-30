# Copyright (c) 2026 Calvin Rose
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to
# deal in the Software without restriction, including without limitation the
# rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
# sell copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
# FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
# IN THE SOFTWARE.

(import ./helper :prefix "" :exit true)
(start-suite)

# Array tests
# e05022f
(defn array=
  "Check if two arrays are equal in an element by element comparison"
  [a b]
  (if (and (array? a) (array? b))
    (= (apply tuple a) (apply tuple b))))
(assert (= (apply tuple @[1 2 3 4 5]) (tuple 1 2 3 4 5)) "array to tuple")
(def arr (array))
(array/push arr :hello)
(array/push arr :world)
(assert (array= arr @[:hello :world]) "array comparison")
(assert (array= @[1 2 3 4 5] @[1 2 3 4 5]) "array comparison 2")
(assert (array= @[:one :two :three :four :five]
                @[:one :two :three :four :five]) "array comparison 3")
(assert (array= (array/slice @[1 2 3] 0 2) @[1 2]) "array/slice 1")
(assert (array= (array/slice @[0 7 3 9 1 4] 2 -2) @[3 9 1]) "array/slice 2")

# Array remove
# 687a3c9
(assert (deep= (array/remove @[1 2 3 4 5] 2) @[1 2 4 5]) "array/remove 1")
(assert (deep= (array/remove @[1 2 3 4 5] 2 2) @[1 2 5]) "array/remove 2")
(assert (deep= (array/remove @[1 2 3 4 5] 2 200) @[1 2]) "array/remove 3")
(assert (deep= (array/remove @[1 2 3 4 5] -2 200) @[1 2 3]) "array/remove 4")

# array/peek
(assert (nil? (array/peek @[])) "array/peek empty")

# array/fill
(assert (deep= (array/fill @[1 1] 2) @[2 2]) "array/fill 1")

# array/concat
(assert (deep= (array/concat @[1 2] @[3 4] 5 6) @[1 2 3 4 5 6]) "array/concat 1")
(def a @[1 2])
(assert (deep= (array/concat a a) @[1 2 1 2]) "array/concat self")

# array/insert
(assert (deep= (array/insert @[:a :a :a :a] 2 :b :b) @[:a :a :b :b :a :a]) "array/insert 1")
(assert (deep= (array/insert @[:a :b] -1 :c :d) @[:a :b :c :d]) "array/insert 2")

# array/remove
(assert-error "removal index 3 out of range [0,2]" (array/remove @[1 2] 3))
(assert-error "expected non-negative integer for argument n, got -1" (array/remove @[1 2] 1 -1))
# at + n used to overflow int32 and skip the clamp, so memmove ran with a
# wild source pointer and a huge length
(assert (deep= (array/remove @[1 2 3 4] 1 2147483647) @[1]) "array/remove huge n")
(assert (deep= (array/remove @[1 2 3 4] -1 2147483647) @[1 2 3]) "array/remove huge n negative at")

# array/pop
(assert (= (array/pop @[1]) 1) "array/pop 1")
(assert (= (array/pop @[]) nil) "array/pop empty")

# Code coverage
(def a1 @[1])
(array/pop a1)
(array/trim a1)
(array/ensure @[1 1] 6 2)

# array/ensure with a growth below 1 used to shrink the backing memory
# below the array's count. A growth of 0 asks realloc for 0 bytes, and a
# negative growth like -858993459 wraps 5 * growth to a capacity of 1, so
# indexing the existing elements read past the new allocation.
(assert-error "array/ensure growth 0" (array/ensure @[1 2 3] 5 0))
(assert-error "array/ensure growth -1" (array/ensure @[1 2 3] 5 -1))
(def a2 @[1 2 3])
(assert-error "array/ensure wrapping growth" (array/ensure a2 5 -858993459))
(assert (deep= a2 @[1 2 3]) "array/ensure leaves array intact")

# array/join
(assert (deep= @[1 2 3] (array/join @[] [1] [2] [3])) "array/join 1")
(assert (deep= @[] (array/join @[])) "array/join 2")
(assert (deep= @[1 :a :b :c] (array/join @[1] @[:a :b] [] [:c])) "array/join 3")
(assert (deep= @[:x :y :z "abc123" "def456"] (array/join @[:x :y :z] ["abc123" "def456"])) "array/join 4")
(assert-error "array/join error 1" (array/join))
(assert-error "array/join error 2" (array/join []))
(assert-error "array/join error 3" (array/join [] "abc123"))
(assert-error "array/join error 4" (array/join @[] "abc123"))
(assert-error "array/join error 5" (array/join @[] "abc123"))

# Regression 1714
(repeat 10
  (assert (deep= (put @[] 100 10) (put (seq [_ :range [0 101]] nil) 100 10)) "regression 1714")
  (assert (deep= (put @[] 200 10) (put (seq [_ :range [0 201]] nil) 200 10)) "regression 1714"))

# array/blit
(assert (deep= (array/blit @[] [1 2 3]) @[1 2 3]) "array/blit tuple")
(assert (deep= (array/blit @[0 0 0] @[1 2] 1) @[0 1 2]) "array/blit dest-start")
(assert (deep= (array/blit @[] [1 2 3 4 5] nil 1 -2) @[2 3 4]) "array/blit src range")
(assert (deep= (array/blit @[] [1 2 3] nil nil nil 2) @[1 nil 2 nil 3]) "array/blit dest-step")
(assert (deep= (array/blit @[] [1 2 3 4 5] nil nil nil 1 -2) @[5 3 1]) "array/blit negative src-step")
(assert (deep= (array/blit @[9 9 9 9] [1 2] 1 nil nil -2) @[9 2 9 1]) "array/blit negative dest-step")
(let [aa @[1 2 3 4 5 6]]
  (assert (deep= (array/blit aa aa nil nil nil 1 2) @[1 3 5 4 5 6]) "array/blit compacts in place")
  (assert (deep= (array/blit aa aa nil nil nil -1 1) @[6 5 4 5 3 1]) "array/blit reverses in place"))
(assert (deep= (array/blit @[] [1 2 3 4 5 6] 0 0 6 1 -2) @[6 4 2]) "array/blit uneven reverse stride")
(assert (deep= (array/blit @[9] [1 2 3] -1 -4 -1 2 2) @[9 1 nil 3]) "array/blit append with gaps")
(assert (deep= (array/blit @[9] [1 2] 0 2 1 -2 -1) @[9]) "array/blit empty range")
(assert (deep= (array/blit @[] [1 2] 0 0 2 -2147483648 -2147483648) @[2]) "array/blit minimum steps")
(let [dst (array/slice [1 2 3])]
  (assert (deep= (array/blit dst dst 1 0 3 2 1) @[1 1 3 2 nil 3]) "array/blit overlap with growth"))
(let [dst (range 11)]
  (assert (deep= (array/blit dst dst 2 0 11 1 2) @[0 1 0 2 4 6 8 10 8 9 10]) "array/blit overlapping contraction across a fixed point"))
(let [dst (range 11)]
  (assert (deep= (array/blit dst dst 0 2 8 2 1) @[2 1 3 3 4 5 5 7 6 9 7]) "array/blit overlapping expansion across a fixed point"))
(let [dst (array/slice [1 2])]
  (assert (deep= (array/concat dst dst dst) @[1 2 1 2 1 2 1 2]) "array/concat repeated self"))
(assert-error "array/blit bytes source" (array/blit @[] "abc"))
(assert-error "array/blit zero step" (array/blit @[] [1] nil nil nil 1 0))
(assert-error "array/blit dest past end" (array/blit @[1] [2] 2))
(assert-error "array/blit src before start" (array/blit @[] [1] 0 -3))
(assert-error "array/blit src past end" (array/blit @[] [1] 0 0 2))
(assert-error "array/blit empty with zero step" (array/blit @[] [] 0 0 0 0))
(assert-error "array/blit positive overflow" (array/blit @[] [1 2 3] 0 0 3 1073741824))
(assert-error "array/blit negative overflow" (array/blit @[] [1 2] 0 0 2 -2147483648))
(assert-error "array/blit step outside int32" (array/blit @[] [1] 0 0 1 1 2147483648))

(end-suite)

