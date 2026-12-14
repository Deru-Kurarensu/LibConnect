# DSA implementation and complexity

These are algorithm-level costs, not end-to-end web latency. All structures are explicit Python classes in `dsa.py`; ADTs and their actual workflow use are in `library.py`.

| Structure | Actual use | Best / average / worst | Auxiliary space |
|---|---|---|---|
| ADT | Resource, BorrowRequest, UsageSession | field access O(1) / O(1) / O(1) | O(1) per fixed-size record |
| Linked List | Active session insertion, search, deletion | insert O(1) throughout; search/delete O(1) / O(n) / O(n) | O(1) per operation |
| Stack | Reversible resource edits, peek and undo | push/pop/peek O(1) throughout | O(1) per operation |
| Queue | FIFO laptop, PC and CCL requests | enqueue/dequeue/front O(1) throughout | O(1) per operation |
| BST | Resource insertion, exact ID lookup, retirement, sorted directory | search/insert/delete O(1) / O(log n) / O(n), average assumes random insertion | O(1) iterative methods |
| BST traversal | Sorted directory | O(n) throughout | O(h) iterative stack |

All structures require O(n) total storage; h is tree height. In-order traversal emits n records. Snapshot loading and rebuilding are additional costs: balanced BST rebuild uses sorting and median-first insertion O(n log n), queue and linked list rebuilds O(n); availability and validation scans, audit history, database reads/writes and network overhead are not represented by individual DSA bounds. The benchmark builds identical synthetic keys in a linked list, balanced BST and skewed BST, then searches for the final key. It measures comparison counts and nanosecond timing separately. At 1,023 records the comparison counts were 1,023 / 10 / 1,023 respectively. This demonstrates the difference between balanced and skewed tree shapes; it is not a measured production latency improvement.

## Suggested demonstration
1. Add at least three fictional test resources (only in a dedicated test project) and search for an existing/missing ID; inspect BST structure and sorted output.
2. Submit two requests as validated test students; attempt to serve the second first and verify rejection; serve the head and inspect Linked List nodes.
3. Return the equipment and observe removal from active sessions; allocate it to the next eligible student.
4. Edit the name of an available resource twice; demonstrate LIFO reversal and prevention of stale undo.
5. Submit conflicting CCL reservations; confirm only the first, reject or cancel as appropriate, demonstrate check-in and completion.
6. Run the benchmark at 31, 127 and 1,023 records; explain worst-case skewed BST and storage costs. Test empty data structures and authorization restrictions.

The local test report accompanies this document. Live browser screenshots, actual Supabase verification and final graded demonstration remain pending.
