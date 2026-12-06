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

# 3e1e25854
(def test-struct {'def 1 'bork 2 'sam 3 'a 'b 'het @[1 2 3 4 5]})
(assert (= (get test-struct 'def) 1) "struct get")
(assert (= (get test-struct 'bork) 2) "struct get")
(assert (= (get test-struct 'sam) 3) "struct get")
(assert (= (get test-struct 'a) 'b) "struct get")
(assert (= :array (type (get test-struct 'het))) "struct get")

# Buffer stuff
# 910cfd7dd
(defn buffer=
  [a b]
  (= (string a) (string b)))

(assert (buffer= @"abcd" @"abcd") "buffer equal 1")
(assert (buffer= @"abcd" (buffer "ab" "cd")) "buffer equal 2")
(assert (not= @"" @"") "buffer not equal 1")
(assert (not= @"abcd" @"abcd") "buffer not equal 2")

(defn buffer-factory
  []
  @"i am a buffer")

(assert (not= (buffer-factory) (buffer-factory)) "buffer instantiation")

(assert (= (length @"abcdef") 6) "buffer length")

# Tuple comparison
# da438a93e
(assert (< [1 2 3] [2 2 3]) "tuple comparison 1")
(assert (< [1 2 3] [2 2]) "tuple comparison 2")
(assert (< [1 2 3] [2 2 3 4]) "tuple comparison 3")
(assert (< [1 2 3] [1 2 3 4]) "tuple comparison 4")
(assert (< [1 2 3] [1 2 3 -1]) "tuple comparison 5")
(assert (> [1 2 3] [1 2]) "tuple comparison 6")

# More numerical tests
# e05022f
(assert (= 1 1.0) "numerical equal 1")
(assert (= 0 0.0) "numerical equal 2")
(assert (= 0 -0.0) "numerical equal 3")
(assert (= 2_147_483_647 2_147_483_647.0) "numerical equal 4")
(assert (= -2_147_483_648 -2_147_483_648.0) "numerical equal 5")

# issue #928 - d7ea122cf
(assert (= (hash 0) (hash (* -1 0))) "hash -0 same as hash 0")

# PR #1958
(let [rng (math/rng 1958)
      distinct-hashes? (fn [xs] (= (length xs) (length (distinct (map hash xs)))))
      samples (seq [n :range [0 41]] (string (math/rng-buffer rng n)))]
  (each s samples
    (assert (= (hash s)
               (hash (string/slice (string "_" s) 1))
               (hash (string (string/slice s 0 (div (length s) 2)) (string/slice s (div (length s) 2))))
               (hash (freeze (buffer s))))
            (string "equal strings hash equal, length " (length s))))
  (assert (distinct-hashes? [[] "" {} @{} @[] nil]) "empty types have different hashes")
  # keyword/slice hashes bytes in place, so this hashes from every alignment
  (each s samples
    (assert (all |(= (keyword s) (keyword/slice (string (string/repeat "_" $) s) $)) (range 8))
            (string "keywords intern from unaligned bytes, length " (length s))))
  (let [t (tabseq [s :in samples] s (length s))]
    (assert (all |(= (length $) (get t (string/slice (string "_" $) 1))) samples)
            "table finds string keys by equal strings"))
  (each s (drop 1 samples)
    (assert (distinct-hashes? [s ;(seq [i :range [0 (length s)] bit :range [0 8]]
                                   (string (put (buffer s) i (bxor (s i) (blshift 1 bit)))))])
            (string "every bit flip changes hash, length " (length s))))
  # tail is zero padded, so only length distinguishes trailing zero bytes
  (assert (distinct-hashes? (seq [n :range [0 41]] (string/repeat "\0" n))) "zero byte runs")
  (assert (distinct-hashes? (seq [n :range [0 41]] (string/repeat "a" n))) "same byte runs")
  (assert (distinct-hashes? ["a" "aac"]) "length vs last byte")
  (assert (distinct-hashes? ["aaaa" "`aaaa"]) "length vs first byte")
  (assert (= (hash {:a 1 "b" [2 3]}) (hash (struct "b" (tuple 2 3) :a 1))) "struct hash ignores construction order")
  (assert (= (hash (struct/with-proto {:p 1} :a 1 :b 2)) (hash (struct/with-proto {:p 1} :b 2 :a 1)))
          "struct with proto hash ignores construction order")
  (assert (= (hash [1 "x" :y]) (hash '(1 "x" :y))) "bracket and paren tuples hash equal")
  (assert (= (hash (int/s64 -5)) (hash (int/s64 "-5"))) "equal s64 hash equal")
  (assert (= (hash (int/u64 "18446744073709551615")) (hash (int/u64 "0xffffffffffffffff"))) "equal u64 hash equal"))

(end-suite)

