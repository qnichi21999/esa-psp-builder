"""Use only synthetic save files and maps. No game or SDK needed."""
import tempfile
from pathlib import Path
import unittest
from PIL import Image
import build
from steam_saves import prepare_saves, read_folder, write_saves

class BuilderTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.pc = self.root/'steam'
        self.pc.mkdir()
        (self.pc/'ESA_save.lar').write_text(
            '[save1]\npaikkax=9\npaikkay=8\npelaajax=72\npelaajay=40\n'
            'hpmax=12\naika=41\nlisa=0001\ntavarat=0000\n[global]\ncredits=1\n')
        for prefix, size in [('Map',(129,101)),('LMap',(257,201))]:
            im = Image.new('RGBA',size,(21,24,31,255))
            im.putpixel((8,2),(0,0,0,0))
            im.putpixel((size[0]-1,size[1]-1),(0,0,0,255))
            im.save(self.pc/(prefix+'1.arr'),format='PNG')

    def test_map_packing(self):
        packed = prepare_saves(self.pc)
        for prefix,x,y in [('Map',128,100),('LMap',256,200)]:
            data = packed[prefix+'1.arr.mask']
            self.assertEqual(len(data),6633)
            self.assertEqual(data[67],1)
            self.assertEqual(data[y*33+x//8],1)
            self.assertEqual(sum(data),2)
        self.assertIn(b'paikkaX=9',packed['ESA_save.lar'])
        self.assertIn(b'lisa=0001',packed['ESA_save.lar'])

    def test_merge_and_no_overwrite(self):
        original = prepare_saves(self.pc)
        old = self.root/'old'
        write_saves(original,old)
        merged = prepare_saves(self.pc,old,slot=1)
        self.assertEqual(merged['Map2.arr.mask'],original['Map1.arr.mask'])
        with self.assertRaises(ValueError):
            write_saves(merged,old)
        self.assertEqual((old/'ESA_save.lar').read_bytes(),original['ESA_save.lar'])
        write_saves(merged,self.root/'result')
        groups,_ = read_folder(self.root/'result')
        self.assertEqual(groups['save2'],groups['save1'])
        self.assertEqual(groups['global']['credits'],'1')
        full = self.root/'full'
        write_saves(prepare_saves(self.pc,self.root/'result'),full)
        with self.assertRaises(ValueError):
            prepare_saves(self.pc,full)

    def test_bad_input(self):
        with self.assertRaises(ValueError):
            prepare_saves(self.pc,slot=3)
        (self.pc/'Map1.arr').unlink()
        with self.assertRaises(ValueError):
            prepare_saves(self.pc)
        (self.pc/'Environmental Station Alpha.exe').write_bytes(b'wrong version')
        with self.assertRaises(ValueError):
            build.check_depot(self.pc)
