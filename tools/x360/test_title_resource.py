"""Verify local title metadata packaging with synthetic inputs. No SDK or game required."""
import os
import struct
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path
from unittest.mock import patch

import build_xex as builder
import verify_native_title_xex as verify


class TitleDatabaseTests(unittest.TestCase):
    def setUp(self):
        self.payload = b'XDBF' + bytes(verify.SPA_SIZE - 4)
        self.raw = bytearray(0x400)
        # A BASIC block with a zero-filled gap before a ten-page read-only resource.
        headers = [(0x2ff, 0x300), (0x3ff, 0x320), (0x10100, 0x82000100),
                   (0x10201, 0x82000000), (0x103ff, 0x340), (0x40006, 0x360)]
        struct.pack_into('>4s5I', self.raw, 0, b'XEX2', 0, 0x400, 0, 0x100, len(headers))
        for i, pair in enumerate(headers):
            struct.pack_into('>II', self.raw, 24 + i * 8, *pair)
        struct.pack_into('>I', self.raw, 0x104, 0xB0000)
        struct.pack_into('>II', self.raw, 0x280, 2, 0x11)
        struct.pack_into('>I', self.raw, 0x29C, 0xA3)
        struct.pack_into('>I8sII', self.raw, 0x300, 20, b'45410806', 0x82010000, len(self.payload))
        struct.pack_into('>6I', self.raw, 0x320, 24, 1, 4, 65532, len(self.payload), 0)
        struct.pack_into('>I', self.raw, 0x36C, verify.TITLE_ID)
        self.raw += b'TEST' + self.payload

    def test_map_by_directory_and_validate_payload(self):
        image, headers, _, _ = verify.read_title(self.raw)
        with self.assertRaisesRegex(ValueError, 'unexpected ARTIST title database'):
            verify.title_resource(self.raw, image, headers)
        with patch.object(verify, 'SPA_SHA256', verify.sha(self.payload)):
            self.assertEqual(verify.title_resource(self.raw, image, headers), (65536, self.payload))
            image[65540] ^= 1
            with self.assertRaisesRegex(ValueError, 'unexpected ARTIST title database'):
                verify.title_resource(self.raw, image, headers)

    def test_missing_spoofed_or_misplaced_resource(self):
        image, headers, _, _ = verify.read_title(self.raw)
        with self.assertRaisesRegex(ValueError, 'missing ARTIST title database'):
            verify.title_resource(self.raw, image, {})
        for pos, value, reason in [(0x300, 36, 'directory'), (0x304, 0, 'directory'),
                                   (0x30C, 0x82000000, 'extent'), (0x310, 4, 'extent'),
                                   (0x29C, 0xA2, 'read-only'), (0x29C, 0x93, 'page coverage'),
                                   (0x280, 1000, 'bounds')]:
            with self.subTest(pos=pos, value=value), self.assertRaisesRegex(ValueError, reason):
                raw = self.raw.copy()
                struct.pack_into('>I', raw, pos, value)
                verify.title_resource(raw, image, headers)

    def test_reject_wrong_input_before_staging(self):
        for pos, value, reason in [(0x36C, 0, 'title ID'), (0x324, 0x10001, 'unencrypted'),
                                   (0x330, 0xB0000, 'block out of bounds')]:
            with self.subTest(pos=pos), self.assertRaisesRegex(ValueError, reason):
                raw = self.raw.copy()
                struct.pack_into('>I', raw, pos, value)
                verify.read_title(raw)

    def test_config_uses_local_input_and_owned_output(self):
        with tempfile.TemporaryDirectory() as d, patch.dict(os.environ, {'BRN_X360_ROOT': ''}):
            root = Path(d)
            game, out = root / 'game', root / 'build & verify'
            game.mkdir()
            out.mkdir()
            (root / 'build.config.toml').write_text('[inputs]\nx360_root = "game"\n', encoding='utf-8')
            with patch.object(builder, 'workflow_root', return_value=root):
                self.assertIsNone(builder.find_artist(None))
                source = game / 'BURNOUT_X360_ARTIST.XEX'
                source.write_bytes(self.raw)
                self.assertEqual(builder.find_artist(None), source.resolve())
                os.environ['BRN_X360_ROOT'] = str(out)
                self.assertIsNone(builder.find_artist(None))
                self.assertEqual(builder.find_artist(source), source.resolve())
                with patch.object(verify, 'SPA_SHA256', verify.sha(self.payload)):
                    spa = builder.artist_spa(source)
            template = builder.resolve(builder.DEFAULT_CONFIG)
            config, staged = builder.config_with_spa(template, out, spa)
            self.assertEqual(staged.read_bytes(), self.payload)
            self.assertEqual(ET.parse(config).find('section').attrib,
                             {'name': '45410806', 'file': str(staged.resolve()), 'memory': 'RO'})
            self.assertIsNone(ET.parse(template).find('section'))
            self.assertEqual(source.read_bytes(), self.raw)


if __name__ == '__main__':
    unittest.main()
