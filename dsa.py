"""Explicit node-based DSA implementations, independent of SQL."""
from dataclasses import dataclass
from time import perf_counter_ns

@dataclass
class Node:
    value: object
    next: 'Node | None' = None

class LinkedList:
    def __init__(self): self.head = None
    def insert(self, value): self.head = Node(value, self.head)
    def __iter__(self):
        p = self.head
        while p: yield p.value; p = p.next
    def search(self, value, key=lambda x:x):
        count=0
        for item in self:
            count+=1
            if key(item)==value: return item,count
        return None,count
    def delete(self, value, key=lambda x:x):
        prev=None; p=self.head
        while p:
            if key(p.value)==value:
                if prev: prev.next=p.next
                else: self.head=p.next
                return True
            prev,p=p,p.next
        return False

class Stack:
    def __init__(self): self.top=None
    def push(self,value): self.top=Node(value,self.top)
    def peek(self): return self.top.value if self.top else None
    def __iter__(self):
        p=self.top
        while p:yield p.value;p=p.next
    def pop(self):
        if not self.top:return None
        value=self.top.value;self.top=self.top.next;return value

class Queue:
    def __init__(self): self.head=self.tail=None
    def enqueue(self,value):
        node=Node(value)
        if self.tail: self.tail.next=node
        else: self.head=node
        self.tail=node
    def front(self): return self.head.value if self.head else None
    def dequeue(self):
        if not self.head:return None
        value=self.head.value;self.head=self.head.next
        if not self.head:self.tail=None
        return value
    def __iter__(self):
        p=self.head
        while p:yield p.value;p=p.next

@dataclass
class TreeNode:
    key: object
    value: object
    left: 'TreeNode | None'=None
    right: 'TreeNode | None'=None

class BST:
    def __init__(self):self.root=None
    def insert(self,key,value):
        if not self.root:self.root=TreeNode(key,value);return True
        p=self.root
        while True:
            if key==p.key:return False
            side='left' if key<p.key else 'right'
            child=getattr(p,side)
            if not child:setattr(p,side,TreeNode(key,value));return True
            p=child
    def search(self,key):
        p=self.root;count=0
        while p:
            count+=1
            if key==p.key:return p.value,count
            p=p.left if key<p.key else p.right
        return None,count
    def trace(self,key):
        p=self.root;path=[]
        while p:
            path.append(p.key)
            if key==p.key:return p.value,path
            p=p.left if key<p.key else p.right
        return None,path
    def structure(self):
        # Breadth-first listing of actual links; no synthetic tree positions.
        result=[];q=Queue()
        if self.root:q.enqueue(self.root)
        while q.front():
            p=q.dequeue();result.append({'id':p.key,'left':p.left.key if p.left else None,'right':p.right.key if p.right else None})
            if p.left:q.enqueue(p.left)
            if p.right:q.enqueue(p.right)
        return result
    def delete(self,key):
        p=self.root;parent=None;side=None
        while p and p.key!=key:
            parent=p;side='left' if key<p.key else 'right';p=getattr(p,side)
        if not p:return False
        if p.left and p.right:
            parent=p;side='right';successor=p.right
            while successor.left:parent=successor;side='left';successor=successor.left
            p.key,p.value=successor.key,successor.value;p=successor
        child=p.left or p.right
        if parent:setattr(parent,side,child)
        else:self.root=child
        return True
    def inorder(self):
        stack=Stack();p=self.root
        while p or stack.peek():
            while p:stack.push(p);p=p.left
            p=stack.pop();yield p.value;p=p.right

def balanced_insert(tree, rows, key):
    ordered=sorted(rows,key=key);todo=[(0,len(ordered))]
    while todo:
        lo,hi=todo.pop()
        if lo<hi:
            mid=(lo+hi)//2;row=ordered[mid];tree.insert(key(row),row)
            todo.extend(((lo,mid),(mid+1,hi)))
    return tree

def benchmark(n=127):
    if not 1<=n<=4095:raise ValueError('Benchmark size must be 1–4095.')
    rows=list(range(1,n+1));linked=LinkedList();tree=balanced_insert(BST(),rows,lambda x:x)
    for row in reversed(rows):linked.insert(row)
    t=perf_counter_ns();_,lc=linked.search(n);lt=perf_counter_ns()-t
    t=perf_counter_ns();_,bc=tree.search(n);bt=perf_counter_ns()-t
    skewed=BST()
    for x in rows:skewed.insert(x,x)
    t=perf_counter_ns();_,sc=skewed.search(n);st=perf_counter_ns()-t
    return {'records':n,'linked_comparisons':lc,'bst_comparisons':bc,'skewed_comparisons':sc,'linked_ns':lt,'bst_ns':bt,'skewed_ns':st}
