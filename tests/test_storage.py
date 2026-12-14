import unittest,tempfile,os
from concurrent.futures import ThreadPoolExecutor
from storage import SQLiteTestStore
from library import LibraryError
from test_library import ADMIN,ASSIST,student
class StorageTests(unittest.TestCase):
 def setUp(self):
  self.dir=tempfile.TemporaryDirectory();self.addCleanup(self.dir.cleanup);self.path=os.path.join(self.dir.name,'test.db');self.profiles={p['user_id']:p for p in [ADMIN,ASSIST,student('a'),student('b')]};self.store=SQLiteTestStore(self.path,self.profiles);self.act(ADMIN,'add',{'id':'L1','name':'Laptop','kind':'laptop'})
 def act(self,p,a,d):return self.store.run(p,lambda lib,p,e:lib.act(p,a,d,e),True)
 def view(self,p):return self.store.run(p,lambda lib,p,e:lib.view(p))
 def test_restart_and_concurrency(self):
  a=self.act(student('a'),'request',{'kind':'laptop'});self.act(student('b'),'request',{'kind':'laptop'});self.store=SQLiteTestStore(self.path,self.profiles)
  def serve(_):
   try:self.act(ASSIST,'serve',{'id':a,'resource':'L1'});return True
   except LibraryError:return False
  with ThreadPoolExecutor(max_workers=2) as pool:self.assertEqual(sum(pool.map(serve,range(2))),1)
  self.assertEqual(self.view(ASSIST)['active_count'],1)
 def test_revoked_student_and_rollback(self):
  a=self.act(student('a'),'request',{'kind':'laptop'});self.profiles['a']=student('a')|{'library_id_validated':False}
  self.assertRaises(LibraryError,self.act,ASSIST,'serve',{'id':a,'resource':'L1'});self.assertEqual(self.view(ASSIST)['requests'][0]['status'],'pending')
 def test_transaction_rollback(self):
  def fail(lib,p,e):lib.act(p,'add',{'id':'L2','name':'New','kind':'laptop'},e);raise RuntimeError('rollback')
  with self.assertRaises(RuntimeError):self.store.run(ADMIN,fail,True)
  self.assertEqual(len(self.view(ADMIN)['resources']),1)
