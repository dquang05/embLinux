# Permissions, ACLs and extended attributes

## Establish effective access

Identify relevant uid/gid, supplementary groups, parent directories and requested operation. Directory read permits listing names; search/execute is needed for lookup. Creation/removal depends on parent-directory permissions and applicable sticky-bit rules, not just the target file's writable bit. Mode bits alone do not describe every denial: ACLs, read-only mounts and security policy can matter. Do not respond to an unexplained error by broadening permissions recursively. See [path resolution](https://man7.org/linux/man-pages/man7/path_resolution.7.html) and [unlink permissions](https://man7.org/linux/man-pages/man2/unlink.2.html).

Attempt the intended authorized operation and handle its result. An access precheck neither reserves the pathname nor predicts a later operation reliably; access normally uses real IDs rather than the effective credentials used for ordinary operations. See [access](https://man7.org/linux/man-pages/man2/access.2.html).

When there is no parent default ACL, creation permissions derive from the requested mode masked by umask. With a default ACL, inheritance and requested mode determine access instead; do not apply the simple mask formula universally. umask is process-wide: avoid changing/restoring it inside a reusable or threaded helper without a process-level policy. Prefer an appropriate creation mode and checked operations on the intended opened object. See [umask](https://man7.org/linux/man-pages/man2/umask.2.html).

## Change and preserve ACLs intentionally

Distinguish an object's access ACL from a directory's default ACL for newly created objects. The mask limits named-user and group-class permissions, not the owner entry or other entry. Group mode bits correspond to the ACL mask when present; chmod can change effective named-user/group access through that correspondence. Inspect the resulting ACL and effective permissions instead of treating one named entry or ls output as the whole policy. See [ACL semantics](https://man7.org/linux/man-pages/man5/acl.5.html).

For programmatic ACL operations, check libacl/header/link and filesystem support, validate constructed ACLs and release allocated ACL objects with acl_free. Prefer appropriate fd-based operations when an open object must remain the target. If a trusted external tool is appropriate, pass separate argv elements and check its status; do not interpolate filenames/users into a shell command. An unsupported ACL or permission failure is not a successfully preserved ACL. See [acl_get_fd](https://man7.org/linux/man-pages/man3/acl_get_fd.3.html) and [acl_free](https://man7.org/linux/man-pages/man3/acl_free.3.html).

## Treat xattrs as sized metadata

Define which attributes must be copied, replaced or intentionally omitted. Namespaces have different access rules; user data must not be treated as an arbitrary security.* or system.* policy update. Values are binary byte sequences, including valid empty values, not necessarily C strings. Availability and limits depend on the filesystem and namespace. See [xattr](https://man7.org/linux/man-pages/man7/xattr.7.html).

Choose path, link or fd variants deliberately: getxattr follows the final link, lgetxattr addresses it, fgetxattr uses the open object. A size query is provisional; check the subsequent read and bound resizing/retries if the value changes. Distinguish an empty value from ENODATA, ERANGE, lack of permission and unsupported operation. Multiple attributes plus file content are not one transaction; define partial-copy/failure behavior if preservation matters. See [getxattr](https://man7.org/linux/man-pages/man2/getxattr.2.html).

Validate relevant creation modes/inheritance, ACL mask effects and exact xattr lengths/bytes on owned fixtures. Effective-access tests require the intended credentials; a privileged run is not evidence for an ordinary user. Report missing tools/libraries/filesystem support. Do not change host users, mount options or global security policy merely to force a passing test.
