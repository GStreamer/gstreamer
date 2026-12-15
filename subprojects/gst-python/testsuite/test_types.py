# -*- Mode: Python -*-
# vi:si:et:sw=4:sts=4:ts=4
#
# gst-python - Python bindings for GStreamer
# Copyright (C) 2007 Johan Dahlin
#
# This library is free software; you can redistribute it and/or
# modify it under the terms of the GNU Lesser General Public
# License as published by the Free Software Foundation; either
# version 2.1 of the License, or (at your option) any later version.
#
# This library is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
# Lesser General Public License for more details.
#
# You should have received a copy of the GNU Lesser General Public
# License along with this library; if not, write to the Free Software
# Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301  USA

import overrides_hack
overrides_hack

from common import TestCase
import unittest
import gc
import sys

import gi
gi.require_version("Gst", "1.0")
from gi.repository import Gst, GObject
Gst.init(None)


def _new_custom_gvalue(testcase, gtype, sample):
    val = GObject.Value(gtype)
    try:
        val.set_value(sample)
    except TypeError as exc:
        if "Unknown value type" in str(exc):
            testcase.skipTest("GObject.Value.set_value() lacks custom GType support")
        raise
    return val


def _check_int_range_converter(testcase, range_cls, min_val, max_val):
    st = Gst.Structure.new_empty("test")
    for r in (range(min_val, max_val, 1), range(min_val, 0, 2)):
        st["range"] = range_cls(r)
        testcase.assertEqual(st["range"], r)

    ir = range_cls(range(100000, 200000, 1000))
    st["range"] = ir
    gc.collect()
    rcs = (
        sys.getrefcount(ir.range),
        sys.getrefcount(ir.range.start),
        sys.getrefcount(ir.range.stop),
        sys.getrefcount(ir.range.step),
    )
    for _ in range(20):
        st["range"] = ir
    gc.collect()
    testcase.assertEqual((
        sys.getrefcount(ir.range),
        sys.getrefcount(ir.range.start),
        sys.getrefcount(ir.range.stop),
        sys.getrefcount(ir.range.step),
    ), rcs)

    for bad in (range(0, max_val + 1, 2), range(min_val - 2, 0, 2), range(0, 10 ** 5000, 2)):
        with testcase.assertRaises(OverflowError):
            st["range"] = range_cls(bad)

    mut = range_cls(range(0, 10, 2))
    for bad in (range(10, 0, 2), range(0, 10, -2), range(1, 10, 2), range(0, 9, 2)):
        mut.range = bad
        rc = sys.getrefcount(mut.range)
        with testcase.assertRaises(ValueError):
            st["range"] = mut
        testcase.assertEqual(sys.getrefcount(mut.range), rc)

    for attrs, exc in (
        ({"start": 100000, "stop": 200000, "step": 0}, ValueError),
        ({"start": 100000, "stop": 200000, "step": "bad"}, TypeError),
        ({"start": 100000, "stop": 200000}, AttributeError),
    ):
        mut.range = type("FakeRange", (), attrs)()
        start_rc = sys.getrefcount(mut.range.start)
        with testcase.assertRaises(exc):
            st["range"] = mut
        testcase.assertEqual(sys.getrefcount(mut.range.start), start_rc)

    del mut.range
    with testcase.assertRaises(AttributeError):
        st["range"] = mut


def _check_sequence_errors(testcase, seq_cls, other_cls):
    st = Gst.Structure.new_empty("test")

    bad_frac = Gst.Fraction(1, 1)
    bad_frac.denom = 0
    with testcase.assertRaises(ValueError):
        st["seq"] = seq_cls([5, bad_frac])

    with testcase.assertRaises(OverflowError):
        st["seq"] = seq_cls([Gst.Bitmask(1 << 64)])

    with testcase.assertRaises(OverflowError):
        st["seq"] = seq_cls([Gst.IntRange(range(0, 2 ** 31, 2))])

    with testcase.assertRaises(OverflowError):
        st["seq"] = seq_cls([2 ** 100])

    cyclic = seq_cls()
    cyclic.append(other_cls([cyclic]))
    with testcase.assertRaises((RecursionError, SystemError)) as cm:
        st["seq"] = cyclic
    if isinstance(cm.exception, SystemError):
        testcase.assertIsInstance(cm.exception.__cause__, RecursionError)

    for bad in ([1, "text"], [seq_cls([1]), seq_cls(["x"])]):
        with testcase.assertRaises(TypeError):
            st["seq"] = seq_cls(bad)

    gobj = GObject.Object()
    with testcase.assertRaises(TypeError):
        st["seq"] = seq_cls([1, gobj])
    gc.collect()
    testcase.assertEqual(gobj.__grefcount__, 1)

    for gtype in ("not-a-gtype", GObject.TYPE_INVALID, GObject.TYPE_NONE, Gst.URIHandler.__gtype__):
        bad_cls = type("BadGType", (), {"__gtype__": gtype})
        with testcase.assertRaises(TypeError):
            st["seq"] = seq_cls([bad_cls()])

    st["seq"] = seq_cls([1, Gst.IntRange(range(2, 10))])
    testcase.assertEqual(list(st["seq"]), [1, range(2, 10)])
    st["seq"] = seq_cls([Gst.Fraction(1, 30), Gst.FractionRange(Gst.Fraction(1, 2), Gst.Fraction(1, 1))])
    testcase.assertEqual(st["seq"][0], Gst.Fraction(1, 30))
    st["seq"] = seq_cls([None])
    testcase.assertEqual(list(st["seq"]), [None])

    mod_before = sys.getrefcount(Gst._overrides_module)
    for _ in range(20):
        seq = st["seq"]
        del seq
    gc.collect()
    testcase.assertEqual(sys.getrefcount(Gst._overrides_module), mod_before)


def _check_sequence_gvalue(testcase, seq_cls):
    val = _new_custom_gvalue(testcase, seq_cls.__gtype__, seq_cls([1, 2]))
    val.set_value(seq_cls([3, 4]))
    testcase.assertEqual(list(val.get_value()), [3, 4])

    for non_seq in (1, {0: 1}):
        with testcase.assertRaises(TypeError):
            val.set_value(non_seq)

    class FailingSequence:
        def __len__(self):
            return 2

        def __getitem__(self, idx):
            if idx == 0:
                return 1
            raise RuntimeError("getitem failed")

    with testcase.assertRaisesRegex(RuntimeError, "getitem failed"):
        val.set_value(FailingSequence())
    testcase.assertEqual(list(val.get_value()), [3, 4])

    bad_frac = Gst.Fraction(1, 1)
    bad_frac.denom = 0
    gobj = GObject.Object()
    for items, exc in (
        ([5, bad_frac], ValueError),
        ([1, "text"], TypeError),
        ([1, gobj], TypeError),
    ):
        with testcase.assertRaises(exc):
            val.set_value(seq_cls(items))
        testcase.assertEqual(list(val.get_value()), [3, 4])
    gc.collect()
    testcase.assertEqual(gobj.__grefcount__, 1)


class TestFraction(TestCase):
    def testConstructor(self):
        Gst.init(None)

        frac = Gst.Fraction(1, 2)
        self.assertEqual(frac.num, 1)
        self.assertEqual(frac.denom, 2)

        frac = Gst.Fraction(1)
        self.assertEqual(frac.num, 1)
        self.assertEqual(frac.denom, 1)

        self.assertRaises(TypeError, Gst.Fraction)

    def testRepr(self):
        Gst.init(None)

        self.assertEqual(repr(Gst.Fraction(1, 2)), '<Gst.Fraction 1/2>')

    def testEqNe(self):
        Gst.init(None)

        frac = Gst.Fraction(1, 2)
        self.assertEqual(frac, frac)
        self.assertEqual(Gst.Fraction(1, 2), Gst.Fraction(1, 2))
        self.assertEqual(Gst.Fraction(2, 4), Gst.Fraction(1, 2))

        self.assertNotEqual(Gst.Fraction(1, 3), Gst.Fraction(1, 2))
        self.assertNotEqual(Gst.Fraction(2, 1), Gst.Fraction(1, 2))

    def testMul(self):
        Gst.init(None)

        self.assertEqual(Gst.Fraction(1, 2) * Gst.Fraction(1, 2), Gst.Fraction(1, 4))
        self.assertEqual(Gst.Fraction(2, 3) * Gst.Fraction(4, 5), Gst.Fraction(8, 15))
        self.assertEqual(Gst.Fraction(1, 3) * Gst.Fraction(4), Gst.Fraction(4, 3))
        self.assertEqual(Gst.Fraction(1, 3) * 4, Gst.Fraction(4, 3))

    def testRMul(self):
        Gst.init(None)

        self.assertEqual(2 * Gst.Fraction(1, 2), Gst.Fraction(1))
        self.assertEqual(4 * Gst.Fraction(1, 2), Gst.Fraction(2))
        self.assertEqual(-10 * Gst.Fraction(1, 2), Gst.Fraction(-5))

    def testDiv(self):
        Gst.init(None)

        self.assertEqual(Gst.Fraction(1, 3) / Gst.Fraction(1, 4), Gst.Fraction(4, 3))
        self.assertEqual(Gst.Fraction(2, 3) / Gst.Fraction(4, 5), Gst.Fraction(10, 12))

        self.assertEqual(Gst.Fraction(1, 3) / Gst.Fraction(4), Gst.Fraction(1, 12))
        self.assertEqual(Gst.Fraction(1, 3) / 4, Gst.Fraction(1, 12))
        self.assertEqual(Gst.Fraction(1, 3) / 2, Gst.Fraction(1, 6))
        self.assertEqual(Gst.Fraction(1, 5) / -4, Gst.Fraction(1, -20))

    def testRDiv(self):
        Gst.init(None)

        self.assertEqual(2 / Gst.Fraction(1, 3), Gst.Fraction(6, 1))
        self.assertEqual(-4 / Gst.Fraction(1, 5), Gst.Fraction(-20, 1))

    def testFloat(self):
        Gst.init(None)

        self.assertEqual(float(Gst.Fraction(1, 2)), 0.5)

    def testPropertyMarshalling(self):
        Gst.init(None)

        obj = Gst.ElementFactory.make("rawvideoparse")
        if not obj:
            obj = Gst.ElementFactory.make("rawvideoparse")

        if not obj:
            # no (raw)videoparse and I don't know of any elements in core or -base using
            # fraction properties. Skip this test.
            return

        value = obj.props.framerate
        self.assertEqual(value.num, 25)
        self.assertEqual(value.denom, 1)

        obj.props.framerate = Gst.Fraction(2, 1)
        value = obj.props.framerate
        self.assertEqual(value.num, 2)
        self.assertEqual(value.denom, 1)

        def bad():
            obj.props.framerate = 1
        self.assertRaises(TypeError, bad)

        value = obj.props.framerate
        self.assertEqual(value.num, 2)
        self.assertEqual(value.denom, 1)

    def testGetFractionValue(self):
        Gst.init(None)

        st = Gst.Structure.from_string("video/x-raw,framerate=10/1")[0]
        value = st["framerate"]

        self.assertEqual(value.num, 10)
        self.assertEqual(value.denom, 1)

    def testSetFractionValue(self):
        Gst.init(None)

        class Int(int):
            # int.is_integer() only exists since Python 3.12
            @property
            def is_integer(self):
                raise AttributeError("is_integer")

        class CustomInt:
            def __init__(self, value):
                self._value = value

            def is_integer(self):
                return True

            def __int__(self):
                return self._value

        class NoInt:
            def is_integer(self):
                return True

        def set_value(num, denom):
            frac = Gst.Fraction(1)
            frac.num = num
            frac.denom = denom
            st = Gst.Structure.new_empty("test")
            st["framerate"] = frac
            return st["framerate"]

        self.assertEqual(set_value(Int(30000), Int(1001)), Gst.Fraction(30000, 1001))
        self.assertEqual(set_value(30.0, 1.0), Gst.Fraction(30, 1))
        self.assertEqual(set_value(2 ** 31 - 1, 1), Gst.Fraction(2 ** 31 - 1, 1))
        self.assertEqual(set_value(float(2 ** 31 - 1), 1.0), Gst.Fraction(2 ** 31 - 1, 1))
        self.assertEqual(set_value(CustomInt(30), CustomInt(1)), Gst.Fraction(30, 1))

        for num, denom in [(1.5, 1), (float("nan"), 1), (float("inf"), 1), ("1", 1), (NoInt(), 1)]:
            self.assertRaises(TypeError, set_value, num, denom)

        for num, denom in [
            (-2 ** 31, 1), (1, 2 ** 31), (2 ** 1024, 1),
            (1e300, 1), (CustomInt(2 ** 1024), 1), (1, 0), (1, 0.0),
        ]:
            self.assertRaises(ValueError, set_value, num, denom)

    def testGetValueRefcountsAndErrors(self):
        Gst.init(None)

        st = Gst.Structure.new_empty("test")
        st["f"] = Gst.Fraction(1, 2)
        st["fr"] = Gst.FractionRange(Gst.Fraction(1, 30), Gst.Fraction(1, 2))
        st["va"] = Gst.ValueArray([Gst.Fraction(1, 3), Gst.Fraction(1, 2)])
        st["vl"] = Gst.ValueList([Gst.Fraction(1, 3), Gst.Fraction(1, 2)])
        st["bm"] = Gst.Bitmask(1)

        st["fr"]
        gc.collect()
        mod_before = sys.getrefcount(Gst._overrides_module)
        frac_before = sys.getrefcount(Gst.Fraction)
        for _ in range(20):
            val = st["fr"]
            del val
        gc.collect()
        self.assertEqual(sys.getrefcount(Gst._overrides_module), mod_before)
        self.assertEqual(sys.getrefcount(Gst.Fraction), frac_before)

        orig_fraction = Gst._overrides_module.Fraction
        calls = 0

        def boom_on_second(*args):
            nonlocal calls
            calls += 1
            if calls == 2:
                raise RuntimeError("boom")
            return orig_fraction(*args)

        Gst._overrides_module.Fraction = boom_on_second
        try:
            for key in ("fr", "va", "vl"):
                calls = 0
                with self.assertRaisesRegex(RuntimeError, "boom"):
                    _ = st[key]
        finally:
            Gst._overrides_module.Fraction = orig_fraction

        gst_dict = Gst.__dict__
        orig_overrides = gst_dict["_overrides_module"]
        try:
            del gst_dict["_overrides_module"]
            for key in ("f", "fr", "va", "vl", "bm"):
                with self.assertRaises(KeyError):
                    _ = st[key]
        finally:
            gst_dict["_overrides_module"] = orig_overrides


class TestFractionRange(TestCase):
    def testConstructor(self):
        Gst.init(None)

        r = Gst.FractionRange(Gst.Fraction(1, 30), Gst.Fraction(1, 2))
        self.assertEqual(r.start, Gst.Fraction(1, 30))
        self.assertEqual(r.stop, Gst.Fraction(1, 2))
        self.assertRaises(TypeError, Gst.FractionRange, Gst.Fraction(1, 2), Gst.Fraction(1, 30))
        self.assertRaises(TypeError, Gst.FractionRange, 2, Gst.Fraction(1, 2))
        self.assertRaises(TypeError, Gst.FractionRange, Gst.Fraction(1, 2), 2)
        self.assertRaises(TypeError, Gst.FractionRange)

    def testRepr(self):
        Gst.init(None)

        self.assertEqual(repr(Gst.FractionRange(Gst.Fraction(1, 30), Gst.Fraction(1, 2))),
                '<Gst.FractionRange [1/30,1/2]>')

    def testGetValue(self):
        Gst.init(None)

        st = Gst.Structure.new_empty("video/x-raw")
        st["range"] = Gst.FractionRange(Gst.Fraction(1, 30), Gst.Fraction(1, 2))
        value = st["range"]

        self.assertEqual(value.start, Gst.Fraction(1, 30))
        self.assertEqual(value.stop, Gst.Fraction(1, 2))

    def testSetValueValidationAndRefcounts(self):
        Gst.init(None)

        st = Gst.Structure.new_empty("test")
        fr = Gst.FractionRange(Gst.Fraction(1, 30), Gst.Fraction(1, 2))
        st["range"] = fr
        gc.collect()
        rcs = (sys.getrefcount(fr.start), sys.getrefcount(fr.stop))
        for _ in range(20):
            st["range"] = fr
        gc.collect()
        self.assertEqual((sys.getrefcount(fr.start), sys.getrefcount(fr.stop)), rcs)

        bad = Gst.FractionRange(Gst.Fraction(1, 30), Gst.Fraction(1, 2))
        bad.start.denom = 0
        rcs = (sys.getrefcount(bad.start), sys.getrefcount(bad.stop))
        with self.assertRaises(ValueError):
            st["range"] = bad
        self.assertEqual((sys.getrefcount(bad.start), sys.getrefcount(bad.stop)), rcs)

        bad.start = Gst.Fraction(1, 2)
        with self.assertRaises(ValueError):
            st["range"] = bad

        bad.stop.num = 1.5
        with self.assertRaises(TypeError):
            st["range"] = bad

        del bad.stop
        start_rc = sys.getrefcount(bad.start)
        with self.assertRaises(AttributeError):
            st["range"] = bad
        self.assertEqual(sys.getrefcount(bad.start), start_rc)


class TestDoubleRange(TestCase):
    def testConstructor(self):
        Gst.init(None)

        r = Gst.DoubleRange(1.2, 3.4)
        self.assertEqual(r.start, 1.2)
        self.assertEqual(r.stop, 3.4)
        self.assertRaises(TypeError, Gst.DoubleRange, {}, 2)
        self.assertRaises(TypeError, Gst.DoubleRange, 2, ())
        self.assertRaises(TypeError, Gst.DoubleRange, 2, 1)
        self.assertRaises(TypeError, Gst.DoubleRange)

    def testRepr(self):
        Gst.init(None)

        self.assertEqual(repr(Gst.DoubleRange(1, 2)), '<Gst.DoubleRange [1.0,2.0]>')

    def testGetValue(self):
        Gst.init(None)

        st = Gst.Structure.new_empty("video/x-raw")
        st["range"] = Gst.DoubleRange(1, 2)
        value = st["range"]

        self.assertEqual(value.start, 1.0)
        self.assertEqual(value.stop, 2.0)

    def testSetValueValidationAndRefcounts(self):
        Gst.init(None)

        st = Gst.Structure.new_empty("test")
        for start, stop in ((-1.0, 2.0), (-2.0, -1.0), (float("-inf"), float("inf"))):
            st["range"] = Gst.DoubleRange(start, stop)
            self.assertEqual((st["range"].start, st["range"].stop), (start, stop))

        dr = Gst.DoubleRange(1.25, 2.75)
        st["range"] = dr
        gc.collect()
        rcs = (sys.getrefcount(dr.start), sys.getrefcount(dr.stop))
        for _ in range(20):
            st["range"] = dr
        gc.collect()
        self.assertEqual((sys.getrefcount(dr.start), sys.getrefcount(dr.stop)), rcs)

        bad = Gst.DoubleRange(1.25, 2.75)
        bad.stop = "bad"
        start_rc = sys.getrefcount(bad.start)
        with self.assertRaises(TypeError):
            st["range"] = bad
        self.assertEqual(sys.getrefcount(bad.start), start_rc)

        bad.start, bad.stop = 10 ** 400, 2.0
        with self.assertRaises(OverflowError):
            st["range"] = bad

        for start, stop in ((2.0, 1.0), (1.0, 1.0), (float("nan"), 1.0), (1.0, float("nan"))):
            bad.start, bad.stop = start, stop
            with self.assertRaises(ValueError):
                st["range"] = bad

        del bad.stop
        with self.assertRaises(AttributeError):
            st["range"] = bad


class TestInt64Range(TestCase):
    @unittest.skipUnless(sys.version_info >= (3, 0), "requires Python 3")
    def testConstructor(self):
        Gst.init(None)

        r = Gst.Int64Range(range(0, 10, 2))
        self.assertEqual(r.range, range(0, 10, 2))
        self.assertRaises(TypeError, Gst.Int64Range, range(1, 10, 2))
        self.assertRaises(TypeError, Gst.Int64Range, range(0, 9, 2))
        self.assertRaises(TypeError, Gst.Int64Range, range(10, 0))
        self.assertRaises(TypeError, Gst.Int64Range, 1)
        self.assertRaises(TypeError, Gst.Int64Range)

    @unittest.skipUnless(sys.version_info >= (3, 0), "requires Python 3")
    def testRepr(self):
        Gst.init(None)

        self.assertEqual(repr(Gst.Int64Range(range(0, 10, 2))), '<Gst.Int64Range [0,10,2]>')

    @unittest.skipUnless(sys.version_info >= (3, 0), "requires Python 3")
    def testGetValue(self):
        Gst.init(None)

        st = Gst.Structure.new_empty("video/x-raw")
        st["range"] = Gst.Int64Range(range(0, 10, 2))
        value = st["range"]

        self.assertEqual(value, range(0, 10, 2))

    def testSetValueValidationAndRefcounts(self):
        Gst.init(None)
        _check_int_range_converter(self, Gst.Int64Range, -2 ** 63, 2 ** 63 - 1)


class TestParamSpec(TestCase):
    def testParamSpecArray(self):
        self.assertEqual(Gst.ParamSpecArray.__gtype__.name, 'GstParamSpecArray')
        self.assertIs(Gst.ParamArray, Gst.ParamSpecArray)

    def testParamSpecFraction(self):
        self.assertEqual(Gst.ParamSpecFraction.__gtype__.name, 'GstParamSpecFraction')
        self.assertIs(Gst.ParamFraction, Gst.ParamSpecFraction)


class TestValueArray(TestCase):
    def testConstructor(self):
        Gst.init(None)

        a = Gst.ValueArray((1, 2, 3))
        self.assertEqual(a.array, [1, 2, 3])

        self.assertRaises(TypeError, Gst.ValueArray, 1)

    def testRepr(self):
        Gst.init(None)

        self.assertEqual(repr(Gst.ValueArray([1, 2, 3])), '<Gst.ValueArray <1,2,3>>')

    def testPropertyMarshalling(self):
        Gst.init(None)

        obj = Gst.ElementFactory.make("rawvideoparse")

        if not obj:
            # no rawvideoparse and I don't know of any elements in core or -base using
            # fraction properties. Skip this test.
            return

        value = obj.props.plane_strides
        self.assertEqual(value[0], 320)
        self.assertEqual(value[1], 160)
        self.assertEqual(value[2], 160)

        obj.props.plane_strides = Gst.ValueArray([640, 320, 320])

        value = obj.props.plane_strides
        self.assertEqual(value[0], 640)
        self.assertEqual(value[1], 320)
        self.assertEqual(value[2], 320)

        def bad():
            obj.props.plane_strides = 1
        self.assertRaises(TypeError, bad)

        value = obj.props.plane_strides
        self.assertEqual(value[0], 640)
        self.assertEqual(value[1], 320)
        self.assertEqual(value[2], 320)

    def testGetValue(self):
        Gst.init(None)

        st = Gst.Structure.new_empty("video/x-raw")
        st["array"] = Gst.ValueArray([Gst.Fraction(1, 30), Gst.Fraction(1, 2)])
        value = st["array"]
        st["array"] = Gst.ValueArray(value)

        self.assertEqual(value[0], Gst.Fraction(1, 30))
        self.assertEqual(value[1], Gst.Fraction(1, 2))

        st["matrix"] = Gst.ValueArray([Gst.ValueArray([0, 1]), Gst.ValueArray([-1, 0])])
        value = st["matrix"]

        self.assertEqual(value[0][0], 0)
        self.assertEqual(value[0][1], 1)
        self.assertEqual(value[1][0], -1)
        self.assertEqual(value[1][1], 0)

    def testAppendPrepend(self):
        array = Gst.ValueArray()
        Gst.ValueArray.append_value(array, 2)
        Gst.ValueArray.prepend_value(array, 1)
        array.append(3)
        array.prepend(0)
        self.assertEqual(len(array), 4)
        self.assertEqual(array[0], 0)
        self.assertEqual(array[1], 1)
        self.assertEqual(array[2], 2)
        self.assertEqual(array[3], 3)
        self.assertEqual(Gst.ValueArray.get_size(array), 4)
        self.assertEqual(Gst.ValueArray.get_value(array, 0), 0)
        self.assertEqual(Gst.ValueArray.get_value(array, 1), 1)
        self.assertEqual(Gst.ValueArray.get_value(array, 2), 2)
        self.assertEqual(Gst.ValueArray.get_value(array, 3), 3)

    def testIterator(self):
        array = Gst.ValueArray([1, 2, 3, 4, 5])
        result = [i for i in array]
        self.assertEqual(result, [1, 2, 3, 4, 5])

    def testErrorHandling(self):
        Gst.init(None)
        _check_sequence_errors(self, Gst.ValueArray, Gst.ValueList)

    def testGValueOverwriteAndErrors(self):
        Gst.init(None)
        _check_sequence_gvalue(self, Gst.ValueArray)


class TestValueList(TestCase):
    def testConstructor(self):
        Gst.init(None)

        a = Gst.ValueList((1, 2, 3))
        self.assertEqual(a.array, [1, 2, 3])

        self.assertRaises(TypeError, Gst.ValueList, 1)

    def testRepr(self):
        Gst.init(None)

        self.assertEqual(repr(Gst.ValueList([1, 2, 3])), '<Gst.ValueList {1,2,3}>')

    def testGetValue(self):
        Gst.init(None)

        st = Gst.Structure.new_empty("video/x-raw")
        st["framerate"] = Gst.ValueList([Gst.Fraction(1, 30), Gst.Fraction(1, 2)])
        value = st["framerate"]

        self.assertEqual(value[0], Gst.Fraction(1, 30))
        self.assertEqual(value[1], Gst.Fraction(1, 2))

        st["matrix"] = Gst.ValueList([Gst.ValueList([0, 1]), Gst.ValueList([-1, 0])])
        value = st["matrix"]

        self.assertEqual(value[0][0], 0)
        self.assertEqual(value[0][1], 1)
        self.assertEqual(value[1][0], -1)
        self.assertEqual(value[1][1], 0)

    def testAppendPrepend(self):
        array = Gst.ValueList()
        Gst.ValueList.append_value(array, 2)
        Gst.ValueList.prepend_value(array, 1)
        array.append(3)
        array.prepend(0)
        self.assertEqual(len(array), 4)
        self.assertEqual(array[0], 0)
        self.assertEqual(array[1], 1)
        self.assertEqual(array[2], 2)
        self.assertEqual(array[3], 3)
        self.assertEqual(Gst.ValueList.get_size(array), 4)
        self.assertEqual(Gst.ValueList.get_value(array, 0), 0)
        self.assertEqual(Gst.ValueList.get_value(array, 1), 1)
        self.assertEqual(Gst.ValueList.get_value(array, 2), 2)
        self.assertEqual(Gst.ValueList.get_value(array, 3), 3)

    def testErrorHandling(self):
        Gst.init(None)
        _check_sequence_errors(self, Gst.ValueList, Gst.ValueArray)

    def testGValueOverwriteAndErrors(self):
        Gst.init(None)
        _check_sequence_gvalue(self, Gst.ValueList)


class TestIntRange(TestCase):
    @unittest.skipUnless(sys.version_info >= (3, 0), "requires Python 3")
    def testConstructor(self):
        Gst.init(None)

        r = Gst.IntRange(range(0, 10, 2))
        self.assertEqual(r.range, range(0, 10, 2))
        self.assertRaises(TypeError, Gst.IntRange, range(1, 10, 2))
        self.assertRaises(TypeError, Gst.IntRange, range(0, 9, 2))
        self.assertRaises(TypeError, Gst.IntRange, range(10, 0))
        self.assertRaises(TypeError, Gst.IntRange, 1)
        self.assertRaises(TypeError, Gst.IntRange)

    @unittest.skipUnless(sys.version_info >= (3, 0), "requires Python 3")
    def testRepr(self):
        Gst.init(None)

        self.assertEqual(repr(Gst.IntRange(range(0, 10, 2))), '<Gst.IntRange [0,10,2]>')

    @unittest.skipUnless(sys.version_info >= (3, 0), "requires Python 3")
    def testGetValue(self):
        Gst.init(None)

        st = Gst.Structure.new_empty("video/x-raw")
        st["range"] = Gst.IntRange(range(0, 10, 2))
        value = st["range"]

        self.assertEqual(value, range(0, 10, 2))

    def testSetValueValidationAndRefcounts(self):
        Gst.init(None)
        _check_int_range_converter(self, Gst.IntRange, -2 ** 31, 2 ** 31 - 1)
        st = Gst.Structure.new_empty("test")
        with self.assertRaises(OverflowError):
            st["range"] = Gst.IntRange(range(0, 2 ** 32, 2))


class TestBitmask(TestCase):
    def testConstructor(self):
        Gst.init(None)

        r = Gst.Bitmask(1 << 5)
        self.assertEqual(r, 1 << 5)

    def testGetValue(self):
        Gst.init(None)

        self.assertEqual(Gst.Structure('test,test=(bitmask)0x20')['test'], 1 << 5)

    def testStr(self):
        Gst.init(None)

        r = Gst.Bitmask(1 << 5)
        if sys.version_info >= (3, 0):
            self.assertEqual(str(r), '0x20')
        else:
            self.assertEqual(str(r), '0x20L')

    def test64BitAndValidationAndRefcounts(self):
        Gst.init(None)

        st = Gst.Structure.new_empty("test")
        for mask, expected in (
            (0, 0),
            (1 << 31, 1 << 31),
            (1 << 63, 1 << 63),
            ((1 << 64) - 1, (1 << 64) - 1),
            (-1, (1 << 64) - 1),
            (-2 ** 63, 1 << 63),
        ):
            st["bm"] = Gst.Bitmask(mask)
            self.assertEqual(st["bm"].v, expected)

        for hex_str, expected in (
            ("0x8000000000000000", 1 << 63),
            ("0xffffffffffffffff", (1 << 64) - 1),
        ):
            parsed = Gst.Structure.from_string(f"test, bm=(bitmask){hex_str}")[0]
            self.assertEqual(parsed["bm"].v, expected)

        bm = Gst.Bitmask(1 << 40)
        st["bm"] = bm
        gc.collect()
        v_rc = sys.getrefcount(bm.v)
        for _ in range(20):
            st["bm"] = bm
        gc.collect()
        self.assertEqual(sys.getrefcount(bm.v), v_rc)

        for bad_val in (-2 ** 63 - 1, 1 << 64):
            bad_bm = Gst.Bitmask(bad_val)
            v_rc = sys.getrefcount(bad_bm.v)
            with self.assertRaises(OverflowError):
                st["bm"] = bad_bm
            self.assertEqual(sys.getrefcount(bad_bm.v), v_rc)

        bad_bm = Gst.Bitmask(1)
        bad_bm.v = "bad"
        v_rc = sys.getrefcount(bad_bm.v)
        with self.assertRaises(TypeError):
            st["bm"] = bad_bm
        self.assertEqual(sys.getrefcount(bad_bm.v), v_rc)

        del bad_bm.v
        with self.assertRaises(AttributeError):
            st["bm"] = bad_bm

    def testGValueMissingAttribute(self):
        Gst.init(None)
        val = _new_custom_gvalue(self, Gst.Bitmask.__gtype__, Gst.Bitmask(1))
        with self.assertRaises(AttributeError):
            val.set_value(1)


class TestFloat(TestCase):
    def testSetProperty(self):
        ''' Test we can set the mix-matrix property on audioconvert

        It requires the Gst.Float class to force the conversion of python float
        to G_TYPE_FLOAT instead of G_TYPE_DOUBLE.
        '''
        Gst.init(None)

        audioconvert = Gst.ElementFactory.make("audioconvert")
        if not audioconvert:
            self.skipTest("audioconvert not available")

        row = Gst.ValueArray([Gst.Float(0.0)])
        matrix = Gst.ValueArray([row])
        audioconvert.set_property("mix-matrix", matrix)

        value = audioconvert.get_property("mix-matrix")
        self.assertEqual(len(value), 1)
        self.assertEqual(len(value[0]), 1)
        self.assertEqual(value[0][0], 0.0)
