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

(assert-error "label only accepts any error" (error "boom"))
(assert-error "label only accepts a keyword error" (error :abc))
(assert-error "label only accepts a nil error" (error nil))

(assert-error "expected string matches" :expected "boom" (error "boom"))
(assert-error "expected keyword matches" :expected :abc (error :abc))
(assert-error "expected nil matches" :expected nil (error nil))
(assert-error "expected check allows extra forms after the throw"
  :expected "boom"
  (error "boom")
  (error "not reached"))

(assert-error-value "assert-error-value requires a throw" "boom" (error "boom"))
(assert-error-value "assert-error-value accepts a nil error" nil (error nil))

# The #1969 example threw an arity error when :be was omitted. A label-only
# assert-error still accepts that. :expected distinguishes the two errors.
(assert-error "missing endian is an error"
  (buffer/push-uint16 @"" 0x1FFFF))
(assert-error "uint16 too large"
  :expected "bad slot #2, expected 16 bit unsigned integer, got 131071"
  (buffer/push-uint16 @"" :be 0x1FFFF))
(assert-error "uint16 too small"
  :expected "bad slot #2, expected 16 bit unsigned integer, got -1"
  (buffer/push-uint16 @"" :be -0x1))

(end-suite)
