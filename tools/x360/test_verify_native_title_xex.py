"""Exercise the native title's CRT order gate without an SDK or a game image."""
import struct
import unittest

from verify_native_title_xex import map_functions, verify_buffer_read, verify_colour_cube, verify_thread_startup


class ThreadStartupTests(unittest.TestCase):
    BASE = 0x82000000
    SYMBOLS = (
        '??__EgThreadHandleTable@?A0xabc123de@@YAXXZ',
        '??__EsTLSAlloc@Thread@EA@@YAXXZ',
        '??__EnLastProcessor@Thread@EA@@YAXXZ',
        '??__E?_mUThreadId@BaseResourcePtr@CgsResource@@1PAXA@@YAXXZ',
    )

    def check_order(self, indices, missing=None):
        image = bytearray(0x400)
        functions = [self.BASE + 0x100 + 8*i for i in range(5)]
        lines = [
            f' 000d:00000010       __xc_a   {self.BASE + 0x210:08x}     xapi0dat.obj',
            f' 000d:00000028       __xc_z   {self.BASE + 0x228:08x}     xapi0dat.obj',
        ]
        for i, symbol in enumerate(self.SYMBOLS):
            if i != missing:
                lines.append(f' 0003:{8*i:08x}       {symbol} {functions[i]:08x} f   unit.obj')
        # 4 stands for an unrelated game constructor. The map always has the
        # same symbol order, while the actual big-endian pointer table changes.
        struct.pack_into('>5I', image, 0x214, *(functions[i] for i in indices))
        return verify_thread_startup(image, self.BASE, lines, ('.data', 0x200, 0x200), ('.text', 0x100, 0x100))

    def test_artist_order(self):
        order = self.check_order([0, 1, 2, 4, 3])
        self.assertEqual(order, {'gThreadHandleTable': 1, 'sTLSAlloc': 2, 'nLastProcessor': 3, '_mUThreadId': 5})

    def test_resource_thread_id_before_table(self):
        # db80f705 registered _mUThreadId at 9762 and the EAThread trio at 9992..9994.
        with self.assertRaisesRegex(ValueError, 'EAThread CRT order'):
            self.check_order([4, 3, 0, 1, 2])

    def test_reordered_or_displaced_thread_initializers(self):
        for table in ([0, 2, 1, 3, 4], [4, 0, 1, 2, 3]):
            with self.subTest(table=table), self.assertRaisesRegex(ValueError, 'EAThread CRT order'):
                self.check_order(table)

    def test_missing_symbol_or_registration_and_duplicate_registration(self):
        with self.assertRaisesRegex(ValueError, 'gThreadHandleTable'):
            self.check_order([0, 1, 2, 3, 4], missing=0)
        for table in ([0, 1, 2, 4, 4], [0, 1, 2, 3, 3]):
            with self.subTest(table=table), self.assertRaisesRegex(ValueError, '_mUThreadId'):
                self.check_order(table)


class BufferReadTests(unittest.TestCase):
    def test_require_the_read_overload(self):
        # Both accessors demangle to the same qualified name. The linked call
        # must go to the const one, regardless of which object supplied it.
        prefix = '?GetResourceRequestInterface@OutputBuffer@GameStateModuleIO@BrnGameState@@'
        result = '?$RequestInterface@$0MAA@@GameDataIO@BrnResource@@XZ'
        lines = [
            f' 0003:00000000 {prefix}QAAPAV{result} 82000100 f i write.obj',
            f' 0003:00000040 {prefix}QBAPBV{result} 82000140 f i read.obj',
            ' 0003:00000080 ?GamePrepare@BrnGameModule@BrnGame@@AAA_NXZ 82000180 f game.obj',
            ' 0003:00000090 after 82000190 f game.obj',
        ]
        image = bytearray(0x200)

        def verify():
            return verify_buffer_read(image, 0x82000000, map_functions(lines), ('.text', 0x100, 0x100),
                                      '?GamePrepare@BrnGameModule@BrnGame@@', prefix)

        for word in (0x4BFFFF81, 0x60000000):  # write overload or no call
            struct.pack_into('>I', image, 0x180, word)
            with self.assertRaisesRegex(ValueError, 'GamePrepare'):
                verify()
        struct.pack_into('>I', image, 0x180, 0x4BFFFFC1)
        self.assertEqual(verify(), [{'call': '0x82000180', 'reader': '0x82000140'}])

    def test_frustum_first_and_next_events_both_require_a_read_lock(self):
        accessor = '?GetCoarseQueryQueue@InputBuffer_Query@SceneManagerIO@CgsSceneManager@@'
        caller = '?ProcessFrustumTestJobRequests@SceneManagerModule@CgsSceneManager@@'
        functions = [(caller, 0x82000100), ('after', 0x82000110),
                     (accessor + 'QAAPAV', 0x82000140), (accessor + 'QBAPBV', 0x82000180)]
        image = bytearray(0x200)

        def verify():
            return verify_buffer_read(image, 0x82000000, functions, ('.text', 0x100, 0x100),
                                      caller, accessor, 2)

        for first, second in [(0x48000041, 0x48000079), (0x48000081, 0x48000039), (0x48000081, 0x60000000)]:
            struct.pack_into('>III', image, 0x100, first, 0x60000000, second)
            with self.assertRaisesRegex(ValueError, 'GetCoarseQueryQueue'):
                verify()
        struct.pack_into('>III', image, 0x100, 0x48000081, 0x60000000, 0x48000079)
        self.assertEqual(verify(), [{'call': '0x82000100', 'reader': '0x82000180'},
                                    {'call': '0x82000108', 'reader': '0x82000180'}])


class ColourCubeTests(unittest.TestCase):
    def test_virtual_slots_select_the_correct_relocation_directions(self):
        image = bytearray(0x200)
        lines = [' 0001:00000000 ??_7RwColourCubeResourceType@CgsResource@@6B@ 82000080 resource.obj']

        def verify():
            return verify_colour_cube(image, 0x82000000, lines, ('.rdata', 0x80, 0x80), ('.text', 0x100, 0x100))

        # Both bodies can already exist under other names. Verify the table's
        # selection even if a stale build inherits the base class's empty FixUp.
        struct.pack_into('>4I', image, 0x100, 0x81640004, 0x7D645850, 0x91640004, 0x4E800020)
        struct.pack_into('>4I', image, 0x110, 0x81640004, 0x7D6B2214, 0x91640004, 0x4E800020)
        struct.pack_into('>I', image, 0x120, 0x4E800020)
        struct.pack_into('>II', image, 0x8C, 0x82000100, 0x82000120)
        with self.assertRaisesRegex(ValueError, 'FixUp'):
            verify()
        struct.pack_into('>II', image, 0x8C, 0x82000110, 0x82000100)
        with self.assertRaisesRegex(ValueError, 'FixDown'):
            verify()
        struct.pack_into('>II', image, 0x8C, 0x82000100, 0x82000110)
        self.assertEqual(verify(), {'vtable': '0x82000080', 'FixDown': '0x82000100', 'FixUp': '0x82000110'})


if __name__ == '__main__':
    unittest.main()
