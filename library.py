"""Business rules for the transactional library snapshot. No framework dependency."""
from dataclasses import dataclass, asdict
from datetime import datetime, timezone, timedelta, date
from zoneinfo import ZoneInfo
from uuid import uuid4
from copy import deepcopy
import re
from auth import authorize, AuthError
from dsa import Queue, Stack, LinkedList, BST, balanced_insert, benchmark

TZ=ZoneInfo('Asia/Manila')
KINDS={'laptop':'Laptop','pc':'Desktop PC','lab':'Content Creation Laboratory'}
STAFF={'admin','library_assistant'}
CONDITIONS={'good','maintenance'}
COLLECTIONS=('resources','requests','sessions','undo_actions','audit_logs')

def blank_state():return {k:[] for k in COLLECTIONS}
class LibraryError(AuthError):
    def __init__(self,message,status=400):super().__init__('library',message,status)

@dataclass
class Resource:
    id:str;name:str;kind:str;condition:str='good';version:int=1;archived:bool=False
    def __post_init__(self):
        if not re.fullmatch(r'[A-Z0-9][A-Z0-9-]{0,31}',self.id):raise LibraryError('Use a resource ID containing letters, numbers or hyphens (up to 32 characters).')
        if not 1<=len(self.name)<=100 or self.kind not in KINDS or self.condition not in CONDITIONS:raise LibraryError('Enter a valid resource name, type and condition.')
@dataclass
class BorrowRequest:
    id:str;user_id:str;kind:str;created_at:str;status:str='pending';resource:str='';slot:str='';purpose:str=''
@dataclass
class UsageSession:
    id:str;request_id:str;user_id:str;resource:str;kind:str;started_at:str;due_at:str;status:str='active';ended_at:str=''

class Library:
    def __init__(self,state,now=None):
        self.state=state;self.now=now or datetime.now(timezone.utc);self.profile_lookup=None
        self.tree=balanced_insert(BST(),[r for r in state['resources'] if not r['archived']],lambda r:r['id'])
        self.active=LinkedList()
        for s in state['sessions']:
            if s['status']=='active':self.active.insert(s)
        self.undo=Stack()
        for a in state['undo_actions']:
            if not a.get('undone'):self.undo.push(a)
    def stamp(self):return self.now.astimezone(timezone.utc).isoformat()
    def audit(self,who,action,target):self.state['audit_logs'].append({'id':str(uuid4()),'actor':who,'action':action,'target':target,'at':self.stamp()})
    def resource(self,id):
        row,_=self.tree.search(id)
        if not row or row['archived']:raise LibraryError('Resource not found.',404)
        return row
    def find(self,collection,id):
        for row in self.state[collection]:
            if row['id']==id:return row
        raise LibraryError('Record not found.',404)
    def occupied(self,id):return self.active.search(id,lambda x:x['resource'])[0] is not None
    def queue(self,r):
        q=Queue()
        for item in self.state['requests']:
            if item['status']=='pending' and item['kind']==r['kind'] and (r['kind']!='lab' or (item['resource'],item['slot'])==(r['resource'],r['slot'])):q.enqueue(item)
        return q
    def slot_time(self,r):return datetime.fromisoformat(r['slot'])
    def has_booking(self,resource,slot=None):
        return any(r['resource']==resource and r['status']=='reserved' and (slot is None or r['slot']==slot) for r in self.state['requests'])
    def available(self,r):return not r['archived'] and r['condition']=='good' and not self.occupied(r['id'])
    def view(self,p):
        role=authorize(p);uid=p['user_id'];staff=role in STAFF
        resources=[dict(r,available=self.available(r)) for r in self.tree.inorder() if not r['archived']]
        groups={};positions={}
        for row in self.state['requests']:
            if row['status']=='pending':
                key=(row['kind'],row['resource'] if row['kind']=='lab' else '',row['slot'])
                if key not in groups:groups[key]=Queue()
                groups[key].enqueue(row)
        for q in groups.values():
            for pos,row in enumerate(q,1):positions[row['id']]=pos
        requests=[dict(r,position=positions.get(r['id'])) for r in self.state['requests'] if staff or r['user_id']==uid]
        sessions=[s.copy() for s in self.state['sessions'] if staff or s['user_id']==uid]
        if staff and self.profile_lookup:
            cache={}
            for item in requests+sessions:
                key=item['user_id']
                if key not in cache:
                    p=self.profile_lookup(key) or {};cache[key]=p.get('full_name','Unavailable profile')+' · '+(p.get('library_id') or 'No library ID')
                item['borrower']=cache[key]
        for item in requests+sessions:
            for key in ('created_at','started_at','due_at','ended_at'):
                if item.get(key):item[key]=datetime.fromisoformat(item[key]).astimezone(TZ).strftime('%Y-%m-%d %H:%M PHT')
        return {'resources':resources,'requests':requests,'sessions':sessions,'active_count':sum(s['status']=='active' for s in sessions),'undo_top':self.undo.peek() if role=='admin' else None,'audit':self.state['audit_logs'][-30:][::-1] if role=='admin' else [],'active_nodes':[s for s in self.active if staff or s['user_id']==uid], 'tree_nodes':self.tree.structure(), 'queue_groups':[{'kind':key[0],'resource':key[1],'slot':key[2],'nodes':[{'id':r['id'],'position':positions[r['id']]} for r in q]} for key,q in groups.items()] if staff else [], 'undo_nodes':[{'resource':a['resource'],'after':a['after']['name']} for a in self.undo] if role=='admin' else []}
    def search_resource(self,key):
        key=key.strip().upper();row,path=self.tree.trace(key);return {'id':key,'record':row,'comparisons':len(path),'path':path}
    def act(self,p,action,data,eligible=lambda uid:True):
        role=authorize(p);uid=p['user_id'];get=lambda k:str(data.get(k,'')).strip();id=get('id').upper() if action in ('add','edit','delete') else get('id')
        if action in ('add','edit','delete','undo','discard_undo') and role!='admin':raise LibraryError('Only administrators may manage inventory.',403)
        if action in ('serve','return','checkin','reject','no_show') and role not in STAFF:raise LibraryError('Only library personnel may process requests.',403)
        if action in ('request','cancel') and role!='student':raise LibraryError('Only validated students may submit or cancel their requests.',403)
        # Expired unconfirmed laboratory requests no longer block a new request.
        for old in self.state['requests']:
            if old['kind']=='lab' and old['status']=='pending' and self.now>=self.slot_time(old):
                old['status']='expired';self.audit(uid,'expire_pending',old['id'])
        if action=='add':
            row=asdict(Resource(id,get('name'),get('kind')))
            if any(r['id']==id for r in self.state['resources']) or not self.tree.insert(id,row):raise LibraryError('This resource ID already exists.',409)
            self.state['resources'].append(row)
        elif action=='edit':
            r=self.resource(id);condition=get('condition')
            if self.occupied(id) or (condition!='good' and self.has_booking(id)):raise LibraryError('Finish active usage or confirmed reservations before changing this resource.',409)
            before=deepcopy(r);new=asdict(Resource(id,get('name'),r['kind'],condition,r['version']+1));r.update(new)
            a={'id':str(uuid4()),'resource':id,'before':before,'after':deepcopy(r),'undone':False};self.undo.push(a);self.state['undo_actions'].append(a)
        elif action=='delete':
            r=self.resource(id)
            if self.occupied(id) or self.has_booking(id) or any(q['status']=='pending' and q['resource']==id for q in self.state['requests']):raise LibraryError('Resource has active or pending dependencies.',409)
            r['archived']=True;r['version']+=1;self.tree.delete(id)
        elif action=='discard_undo':
            a=self.undo.peek()
            if not a:raise LibraryError('No undo action remains.',409)
            a['undone']=True; a['discarded']=True;self.undo.pop();id=a['resource']
        elif action=='undo':
            a=self.undo.peek()
            if not a:raise LibraryError('No reversible changes remain.',409)
            r=self.resource(a['resource'])
            # Ignore version only after prior LIFO reversals; compare full business fields.
            fields=('id','name','kind','condition','archived')
            if r['version']!=a['after']['version'] or any(r[k]!=a['after'][k] for k in fields) or self.occupied(r['id']) or self.has_booking(r['id']):raise LibraryError('The resource changed or has dependencies. Undo is unsafe.',409)
            version=r['version']+1;r.update(a['before']);r['version']=version;a['undone']=True;self.undo.pop();id=r['id']
            # Permit a preceding edit of the same resource only if versions were consecutive.
            for previous in reversed(self.state['undo_actions']):
                if not previous['undone'] and previous['resource']==id:
                    if previous['after']['version']==a['before']['version']:previous['after']['version']=version
                    break
        elif action=='request':
            kind=get('kind');resource='';slot='';purpose=''
            if kind not in KINDS:raise LibraryError('Select a valid service.')
            if kind=='lab':
                resource=self.resource(get('resource').upper())['id'];r=self.resource(resource)
                if r['kind']!='lab' or r['condition']!='good':raise LibraryError('Select an available laboratory.')
                try:
                    day=date.fromisoformat(get('date'));hour=int(get('hour'));start=datetime(day.year,day.month,day.day,hour,tzinfo=TZ)
                except (ValueError,OverflowError):raise LibraryError('Enter a valid date and hour.') from None
                if hour not in range(8,17) or not self.now<start<=self.now+timedelta(days=30):raise LibraryError('Choose a future one-hour slot from 8 AM to 5 PM within 30 days.')
                slot=start.isoformat();purpose=get('purpose')
                if not 1<=len(purpose)<=200:raise LibraryError('Enter a reservation purpose (up to 200 characters).')
            if not any(r['kind']==kind and not r['archived'] for r in self.state['resources']):raise LibraryError('No resources have been configured for this service.',409)
            if any(r['user_id']==uid and r['kind']==kind and r['status'] in ('pending','reserved','active') for r in self.state['requests']):raise LibraryError('You already have an open request for this service.',409)
            id=str(uuid4());row=asdict(BorrowRequest(id,uid,kind,self.stamp(),resource=resource,slot=slot,purpose=purpose));q=self.queue(row);q.enqueue(row);self.state['requests'].append(row)
        elif action in ('serve','reject','cancel','checkin','no_show'):
            r=self.find('requests',id)
            if action=='cancel':
                if r['user_id']!=uid:raise LibraryError('You cannot cancel another student’s request.',403)
                if r['status'] not in ('pending','reserved'):raise LibraryError('This request cannot be canceled.',409)
                r['status']='canceled'
            elif action=='reject':
                if r['status']!='pending':raise LibraryError('Only pending requests can be rejected.',409)
                r['status']='rejected'
            elif action=='no_show':
                if r['status']!='reserved' or self.now<self.slot_time(r)+timedelta(minutes=15):raise LibraryError('No-show cancellation is allowed after the 15-minute grace period.',409)
                r['status']='canceled'
            elif action=='serve':
                if r['status']!='pending':raise LibraryError('This request is no longer pending.',409)
                q=self.queue(r)
                if q.front() is not r:raise LibraryError('Process the first request in this queue.',409)
                if not eligible(r['user_id']):raise LibraryError('Student is no longer eligible; reject the request.',409)
                res=self.resource(get('resource').upper())
                if res['kind']!=r['kind'] or res['condition']!='good':raise LibraryError('Choose a suitable resource in good condition.',409)
                if r['kind']=='lab':
                    if res['id']!=r['resource'] or self.has_booking(res['id'],r['slot']) or self.now>=self.slot_time(r):raise LibraryError('The requested slot is unavailable or expired.',409)
                    q.dequeue();r['status']='reserved'
                else:
                    if not self.available(res):raise LibraryError('Resource is currently unavailable.',409)
                    q.dequeue();id=self.start(r,res)
            else:
                if r['status']!='reserved' or r['kind']!='lab':raise LibraryError('No confirmed laboratory reservation.',409)
                if not eligible(r['user_id']):raise LibraryError('Student is no longer eligible.',409)
                start=self.slot_time(r)
                if not start<=self.now<start+timedelta(minutes=15):raise LibraryError('Check-in is allowed during the first 15 minutes of the booked slot.',409)
                res=self.resource(r['resource'])
                if not self.available(res):raise LibraryError('Laboratory is currently occupied or under maintenance.',409)
                id=self.start(r,res)
        elif action=='return':
            s,_=self.active.search(id,lambda x:x['id'])
            if not s:raise LibraryError('Active session not found or already completed.',409)
            condition=get('condition')
            if condition not in CONDITIONS:raise LibraryError('Select the returned resource condition.')
            r=self.resource(s['resource']);r['condition']=condition;r['version']+=1
            s['status']='completed';s['ended_at']=self.stamp();self.find('requests',s['request_id'])['status']='completed';self.active.delete(id,lambda x:x['id'])
        else:raise LibraryError('Unknown operation.',404)
        self.audit(uid,action,id);return id
    def start(self,r,res):
        due=self.slot_time(r)+timedelta(hours=1) if r['kind']=='lab' else self.now+timedelta(hours=2 if r['kind']=='laptop' else 1)
        id=str(uuid4());s=asdict(UsageSession(id,r['id'],r['user_id'],res['id'],r['kind'],self.stamp(),due.isoformat()));self.active.insert(s);self.state['sessions'].append(s);r['status']='active';r['resource']=res['id'];return id
