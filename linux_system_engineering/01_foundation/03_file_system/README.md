# Chapter 03: File System

## Objectives
- Understand the theoretical foundations of file systems (VFS, Inodes, Allocation, Caching).
- Master the Universal I/O Model (`open`, `read`, `write`, `close`).
- Understand advanced file attributes, Extended Attributes (EA), and Access Control Lists (ACLs).
- Learn how to monitor file events using the `inotify` API.

## References
- **Operating System Concepts**: Chapters 13, 14, 15.
- **TLPI**: Chapters 4, 5, 14, 15, 16, 17, 18, 19.

## Usage Instructions
- **Phase 1:** Read the OS theoretical concepts in `docs/1_vfs_inode_links.md`.
- **Phase 2:** Read the Universal I/O API documentation in `docs/2_universal_io.md`.
- **Phase 3:** Read about advanced file permissions and event monitoring in `docs/3_acl_and_inotify.md`.
- Build with the local [Makefile](Makefile): `make`. Inspect [byte I/O](src/file_io_demo.c), [links](src/links_demo.c) and [inotify](src/inotify_demo.c).

## Disposable execution and ownership

Copy authored files into a fresh workspace; never run stale checkout binaries:

```bash
lab_dir=$(mktemp -d /tmp/mod03-labs-XXXXXX)
cp -a Makefile README.md docs src "$lab_dir/"
(cd "$lab_dir" && make && timeout --kill-after=1s 8s ./build/file_io_demo &&
 timeout --kill-after=1s 8s ./build/links_demo &&
 timeout --kill-after=1s 8s ./build/inotify_demo)
rm -rf -- "$lab_dir" # only the directory just created by this recipe
```

All three create unique owned fixtures in their working directory and check cleanup. The file-I/O lesson completes/verifies the payload and EOF; the link lesson compares inode identity and symlink type. Inotify watches a private directory, copies event headers without alignment assumptions, requires its exact child's success and an owned IN_CREATE, and uses a three-second monotonic progress budget. Linux facilities, scheduling and blocking output still require the external supervisor; no hard realtime guarantee or general filesystem framework is implied.

`inotify_demo no-event` intentionally times out internally (exit1); `child-fail` deliberately fails its child (exit1); invalid mode is exit2. Default/normal returns0. It sets standalone SIGCHLD policy, not a caller-state-preserving library policy. Cleanup only targets its unreaped child and private paths. Abrupt SIGKILL cannot guarantee application cleanup. [Later readiness/timeout depth](../../03_system_and_io/12_io_model/docs/core_knowledge.md).
