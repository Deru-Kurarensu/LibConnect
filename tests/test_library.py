import unittest
from datetime import datetime, timezone, timedelta
from library import Library, LibraryError, blank_state
from dsa import Queue, Stack, LinkedList, BST, benchmark

ADMIN={'user_id':'admin','role':'admin','active':True}
ASSIST={'user_id':'assistant','role':'library_assistant','active':True}
def student(id): return {'user_id':id,'role':'student','active':True,'library_id_validated':True,'library_id':id}
class DSATests(unittest.TestCase):
 def test_queue_stack_list(self):
  q=Queue(); s=Stack(); l=LinkedList()
  for x in [1,2,3]: q.enqueue(x);s.push(x);l.insert(x)
  self.assertEqual([q.dequeue(),q.dequeue(),q.dequeue(),q.dequeue()],[1,2,3,None]);self.assertIsNone(q.front());q.enqueue(9);self.assertEqual(q.front(),9)
  self.assertEqual([s.peek(),s.pop(),s.pop(),s.pop(),s.pop()],[3,3,2,1,None]);self.assertTrue(l.delete(2));self.assertEqual(list(l),[3,1]);self.assertFalse(l.delete(8))
 def test_bst(self):
  t=BST()
  for x in [4,2,6,1,3,5,7]: t.insert(x,x)
  self.assertFalse(t.insert(4,4));self.assertEqual(t.search(5)[0],5);self.assertTrue(t.delete(4));self.assertTrue(t.delete(1));self.assertTrue(t.delete(2));self.assertEqual([x for x in t.inorder()],[3,5,6,7]);self.assertIsNone(t.search(42)[0]);self.assertFalse(t.delete(42))
 def test_benchmark(self):
  b=benchmark(127);self.assertEqual(b['linked_comparisons'],127);self.assertLessEqual(b['bst_comparisons'],7);self.assertEqual(b['skewed_comparisons'],127)
class LibraryTests(unittest.TestCase):
 def setUp(self):
  self.state=blank_state(); self.lib=Library(self.state, now=datetime(2026,12,13,0,tzinfo=timezone.utc));self.lib.act(ADMIN,'add',{'id':'LT-001','name':'Laptop 1','kind':'laptop'});self.lib.act(ADMIN,'add',{'id':'PC-001','name':'PC 1','kind':'pc'});self.lib.act(ADMIN,'add',{'id':'CCL-001','name':'Studio','kind':'lab'})
 def submit(self,who,kind='laptop',**kw):return self.lib.act(student(who),'request',dict(kind=kind,**kw))
 def test_fifo_and_return(self):
  a=self.submit('a');b=self.submit('b');self.assertRaises(LibraryError,self.lib.act,ASSIST,'serve',{'id':b,'resource':'LT-001'}); sid=self.lib.act(ASSIST,'serve',{'id':a,'resource':'LT-001'}); self.assertRaises(LibraryError,self.lib.act,ASSIST,'serve',{'id':b,'resource':'LT-001'}); self.lib.act(ASSIST,'return',{'id':sid,'condition':'good'});self.lib.act(ASSIST,'serve',{'id':b,'resource':'LT-001'});self.assertRaises(LibraryError,self.lib.act,ASSIST,'return',{'id':sid,'condition':'good'})
 def test_access(self):
  self.assertRaises(Exception,self.lib.act,student('a')|{'library_id_validated':False},'request',{'kind':'pc'});self.assertRaises(LibraryError,self.lib.act,ASSIST,'delete',{'id':'LT-001'});self.assertRaises(LibraryError,self.lib.act,student('a'),'add',{'id':'X','name':'X','kind':'pc'});a=self.submit('a');self.assertRaises(LibraryError,self.lib.act,student('b'),'cancel',{'id':a});self.assertEqual(self.lib.view(student('b'))['requests'],[])
 def test_duplicate_and_undo(self):
  self.assertRaises(LibraryError,self.submit,'a','bad');self.submit('a');self.assertRaises(LibraryError,self.submit,'a');self.lib.act(ADMIN,'edit',{'id':'LT-001','name':'New name','condition':'good'});self.lib.act(ADMIN,'undo',{});self.assertEqual(self.state['resources'][0]['name'],'Laptop 1');self.assertRaises(LibraryError,self.lib.act,ADMIN,'add',{'id':'lt-001','name':'Other','kind':'pc'})
 def test_lab_slots(self):
  slot={'date':'2026-12-14','hour':'9','resource':'CCL-001','purpose':'Project'};a=self.submit('a','lab',**slot);b=self.submit('b','lab',**slot);self.assertRaises(LibraryError,self.lib.act,ASSIST,'serve',{'id':b,'resource':'CCL-001'});self.lib.act(ASSIST,'serve',{'id':a,'resource':'CCL-001'});self.assertRaises(LibraryError,self.lib.act,ASSIST,'serve',{'id':b,'resource':'CCL-001'});self.assertRaises(LibraryError,self.lib.act,ASSIST,'checkin',{'id':a});self.lib.act(student('a'),'cancel',{'id':a});self.lib.act(ASSIST,'serve',{'id':b,'resource':'CCL-001'});self.lib.now=datetime(2026,12,14,1,5,tzinfo=timezone.utc);sid=self.lib.act(ASSIST,'checkin',{'id':b});self.lib.act(ASSIST,'return',{'id':sid,'condition':'good'})
 def test_lifo_two_edits_and_stale_undo(self):
  self.lib.act(ADMIN,'edit',{'id':'LT-001','name':'Second','condition':'good'});self.lib.act(ADMIN,'edit',{'id':'LT-001','name':'Third','condition':'good'});self.lib.act(ADMIN,'undo',{});self.lib.act(ADMIN,'undo',{});self.assertEqual(self.state['resources'][0]['name'],'Laptop 1')
  self.lib.act(ADMIN,'edit',{'id':'LT-001','name':'Changed','condition':'good'});sid=self.lib.act(ASSIST,'serve',{'id':self.submit('a'),'resource':'LT-001'});self.lib.act(ASSIST,'return',{'id':sid,'condition':'good'});self.assertRaises(LibraryError,self.lib.act,ADMIN,'undo',{});self.lib.act(ADMIN,'discard_undo',{})
 def test_no_show_and_bad_slot(self):
  self.assertRaises(LibraryError,self.submit,'a','lab',date='2026-12-14',hour='24',resource='CCL-001',purpose='Test')
  a=self.submit('a','lab',date='2026-12-14',hour='9',resource='CCL-001',purpose='Test');self.lib.act(ASSIST,'serve',{'id':a,'resource':'CCL-001'});self.assertRaises(LibraryError,self.lib.act,ASSIST,'no_show',{'id':a});self.lib.now=datetime(2026,12,14,1,16,tzinfo=timezone.utc);self.lib.act(ASSIST,'no_show',{'id':a});self.assertEqual(self.state['requests'][0]['status'],'canceled')
 def test_retirement_preserves_history_and_id(self):
  self.lib.act(ADMIN,'delete',{'id':'PC-001'});self.assertIsNone(self.lib.search_resource('PC-001')['record']);self.assertRaises(LibraryError,self.lib.act,ADMIN,'add',{'id':'PC-001','name':'Other','kind':'pc'});self.assertEqual(len(self.lib.view(ADMIN)['resources']),2)
 def test_maintenance_and_dependencies(self):
  a=self.submit('a');sid=self.lib.act(ASSIST,'serve',{'id':a,'resource':'LT-001'});self.assertRaises(LibraryError,self.lib.act,ADMIN,'delete',{'id':'LT-001'});self.lib.act(ASSIST,'return',{'id':sid,'condition':'maintenance'});b=self.submit('b');self.assertRaises(LibraryError,self.lib.act,ASSIST,'serve',{'id':b,'resource':'LT-001'})
if __name__=='__main__':unittest.main()
