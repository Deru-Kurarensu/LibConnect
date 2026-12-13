# Big-O analysis

Symbols: `n` books, `h` height of the BST, `a` active reservations,
`w` students waiting for one book, `W` students waiting for all books.

## Data structures

| Operation | Best | Average | Worst | Extra space |
|---|---|---|---|---|
| BST search, insert, delete | O(1) | O(log n) | O(n) | O(1) |
| BST in-order traversal | O(n) | O(n) | O(n) | O(h) recursion |
| Linked list push back | O(1) | O(1) | O(1) | O(1) |
| Linked list search | O(1) | O(n) | O(n) | O(1) |
| Linked list remove matching | O(n) | O(n) | O(n) | O(1) |
| Stack push, pop, peek | O(1) | O(1) | O(1) | O(1) |
| Queue enqueue, dequeue, front | O(1) | O(1) | O(1) | O(1) |

`removeIf` is O(n) even in the best case because it always checks every node.

## Main operations of the system

These count the work on the in-memory structures.

| Operation | Time | Why |
|---|---|---|
| Find by code | O(h) | BST search |
| Directory | O(n) | In-order traversal |
| Search by title | O(n · L) | The tree is not ordered by title; L = title length |
| Add or remove a book | O(h) | BST insert or delete |
| Reserve | O(n + a + W) | Counting the student's reservations visits every book and queue |
| Pick up, return, cancel | O(h + a + w) | Find the book, scan the list, copy or rotate the queue |
| Undo | O(h + a + k log k) | Restore one book; k = its reservations, sorted by arrival |
| Startup | O((n + R) log n) | Build a balanced tree, then place R reservations |

Each change also rewrites the rows of **one** book in SQLite (up to `w` plus the
number of copies), inside a transaction.

Memory: O(n + R) for the data, plus O(U · k) for U undoable actions.

**Possible improvement:** keeping a second tree keyed by student ID would remove
the O(n + W) part of Reserve, at the cost of more memory and more to keep in step.

## BST compared with linked list

Menu option 14 searches for every key once. One run:

| n | Structure | Height | Average comparisons |
|---|---|---|---|
| 1,000 | Linked list | 1,000 | 500.5 |
| 1,000 | BST, shuffled input | 22 | 12.1 |
| 1,000 | BST, sorted input | 1,000 | 500.5 |
| 10,000 | Linked list | 10,000 | 5,000.5 |
| 10,000 | BST, shuffled input | 29 | 17.0 |
| 10,000 | BST, sorted input | 10,000 | 5,000.5 |

Ten times more data makes the list do ten times more work, while the shuffled
BST needs only about 5 more comparisons.

Sorted input makes every node go to the right, so the tree becomes a linked
list. SQLite returns books sorted by code, so at startup we insert the middle
book first, then the middle of each half. Books added one at a time afterwards
are not rebalanced until the next start. An AVL or red-black tree would
rebalance on every insert.
