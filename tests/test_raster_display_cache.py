"""Structural display-store budget; executable ANGLE fixtures prove pixel parity."""
from pathlib import Path
import unittest
ROOT = Path(__file__).resolve().parents[1]

class RasterDisplayCacheTest(unittest.TestCase):
    def test_ordered_tile_defers_only_display_stores_until_last_committed_write(self):
        source = (ROOT / 'replay/raster.comp').read_text()
        self.assertIn('uvec2 tileDisplay;', source)
        self.assertIn('uint tileDisplayDirty=0u;', source)
        self.assertIn('void writeDisplay(uint x,uint y,uint value)', source)
        helper = source.split('void writeDisplay(uint x,uint y,uint value)',1)[1].split('// Override only',1)[0]
        self.assertIn('if(batchConfiguration!=0)', helper)
        self.assertIn('tileDisplay[x&1u]=value;', helper)
        self.assertIn('tileDisplayDirty|=1u<<(x&1u);', helper)
        self.assertIn('else displayOverrides[y*1024u+x]=value;', helper)
        pixel = source.split('uint stockWrite',1)[1].split('uint rasterizedWord',1)[0]
        self.assertNotIn('displayOverrides[', pixel)
        self.assertIn('writeDisplay(x,y,0u);', pixel)
        self.assertIn('writeDisplay(x,y,correctedTexel!=0u ? correctedColor|65536u : 0u);', pixel)
        tile = source.split('void runOrderedTile()',1)[1].split('void main()',1)[0]
        flush = tile.split('if(touched)vram[index]=value;',1)[1]
        self.assertIn('if((tileDisplayDirty&1u)!=0u)displayOverrides[y*1024u+x]=tileDisplay.x;', flush)
        self.assertIn('if((tileDisplayDirty&2u)!=0u)displayOverrides[y*1024u+x+1u]=tileDisplay.y;', flush)
        # Authoritative packed VRAM already persists; never add per-halfword stores.
        self.assertEqual(tile.count('vram[index]='), 1)

if __name__ == '__main__':
    unittest.main()
