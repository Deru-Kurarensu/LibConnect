# Demo script

Delete `libconnect.db` first so the sample books are fresh.

| Step | Menu | Input | What to point out |
|---|---|---|---|
| 1 | 1 | | BST in-order traversal gives a sorted list |
| 2 | 2 | `CPE-201` | Only a few nodes examined |
| 3 | 6 | `CPE-150`, `2024-001`, Ana | One copy, so it is READY (linked list) |
| 4 | 6 | `CPE-150`, `2024-002`, Ben | Goes to the queue |
| 5 | 6 | `CPE-150`, `2024-003`, Cara | Behind Ben |
| 6 | 11 | `CPE-150` | FIFO order |
| 7 | 7 | `CPE-150`, `2024-001` | BORROWED |
| 8 | 8 | `CPE-150`, `2024-001` | Ben is promoted automatically |
| 9 | 12 | | Stack: the return is undone, Ben is waiting again |
| 10 | 13 | | Saved history |
| 11 | 14 | | BST against linked list |
| 12 | 0, then run again | | Data is still there (SQLite) |

# Questions you may be asked

**Why a BST for books?** Lookup by code is O(log n) on average, and in-order
traversal lists books sorted without a separate sort.

**What is its weakness?** It does not balance itself. Sorted input makes it O(n).

**How does delete work with two children?** The node takes the key and value of
its in-order successor (leftmost node of the right subtree), and the successor
is unlinked.

**Why a queue for the waitlist?** The first student to ask must be served first.

**Why a stack for undo?** The most recent action must be reversed first.

**How does undo work?** Before each change we copy the state of the one affected
book. Undo restores that copy in memory and in the database.

**Why a linked list for active reservations?** Records are added and removed
often, and nothing has to be shifted. Finding one is O(n).

**Why both structures and a database?** SQLite keeps data between runs. The
structures are what the program searches and updates while it runs.

**Is it safe from SQL injection?** Yes. Values are bound to prepared statements.

**What would you improve?** Self-balancing tree, due dates, student and
librarian logins.
