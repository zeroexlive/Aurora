import os,tempfile,unittest,time
from pathlib import Path
import importlib.machinery, importlib.util
loader=importlib.machinery.SourceFileLoader('clipboard',str(Path(__file__).resolve().parents[1]/'apps/aurora-clipboard'))
spec=importlib.util.spec_from_loader(loader.name,loader);m=importlib.util.module_from_spec(spec);loader.exec_module(m)
class Tests(unittest.TestCase):
 def setUp(self):
  self.tmp=tempfile.TemporaryDirectory();m.ROOT=Path(self.tmp.name)/'data';self.c=m.db()
 def tearDown(self):self.c.close();self.tmp.cleanup()
 def test_dedup(self):
  self.assertTrue(m.store(self.c,'text',b'hello'));self.assertTrue(m.store(self.c,'text',b'hello'));self.assertEqual(self.c.execute('select count(*) from clips').fetchone()[0],1)
 def test_invalid(self):
  self.assertFalse(m.store(self.c,'text',b'\xff'));self.assertFalse(m.store(self.c,'image',b'invalid'));self.assertFalse(m.store(self.c,'text',b'x'*65537))
 def test_retention(self):
  m.store(self.c,'text',b'old');m.store(self.c,'text',b'pinned');self.c.execute('update clips set touched=0');self.c.execute("update clips set pinned=1 where data=?",(b'pinned',));m.prune(self.c);self.assertEqual(self.c.execute('select data from clips').fetchall(),[(b'pinned',)])
 def test_private(self):
  (m.ROOT/'private').touch();self.assertFalse(m.capture(self.c))
 def test_cap(self):
  for i in range(110):m.store(self.c,'text',str(i).encode())
  self.assertEqual(self.c.execute('select count(*) from clips').fetchone()[0],100)
if __name__=='__main__':unittest.main()
