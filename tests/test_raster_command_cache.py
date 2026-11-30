"""Shader work-budget regression; pixel/STORE correctness is exercised by ANGLE.

Prevent reintroducing lane-multiplied SSBO command fetches in ordered tiles.
This is a structural cost contract, not a Switch timing assertion.
"""
from pathlib import Path
import re
import unittest
ROOT = Path(__file__).resolve().parents[1]

class RasterCommandCacheTest(unittest.TestCase):
    def test_one_shared_command_slot_and_two_coalesced_fetches_per_lane(self):
        source = (ROOT / 'replay/raster.comp').read_text()
        self.assertRegex(source, r'shared\s+uint\s+tileCommand\[64\]')
        tile = source.split('void runOrderedTile()', 1)[1].split('void main()', 1)[0]
        self.assertIn('tileCommand[lane]=commandWords[commandOffset+lane]', tile)
        self.assertIn('tileCommand[lane+32u]=commandWords[commandOffset+lane+32u]', tile)
        self.assertEqual(tile.count('commandWords['), 2)
        self.assertIn('batchConfiguration!=0 ? tileCommand[(field)]', source)
        # Every lane must load/publish and finish using the slot before overwrite.
        self.assertEqual(tile.count('memoryBarrierShared();'), 2)
        self.assertEqual(tile.count('barrier();'), 2)
        self.assertNotIn('continue;', tile)
        # Avoid 32-slot caches that destroy the existing small shared-memory budget.
        self.assertNotRegex(source, r'tileCommand\[\s*(2048|32\s*\*\s*64)\s*\]')

if __name__ == '__main__':
    unittest.main()
