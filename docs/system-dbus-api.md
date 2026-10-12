# System D-Bus Authorization Contract

## Security Boundary

The system manager is a privileged service and its system D-Bus API is a
security boundary. The implemented interface is
`io.github.btrfsbackup.Manager1` and is protected by a default-deny bus policy.
Mutating methods obtain the caller identity from the active D-Bus
connection and polkit subject; they must never trust a UID, PID, user name, or
authorization result supplied as a method argument.

Globally readable status methods expose only presentation-safe information.
Provisioning discovery additionally requires an active local caller. Its
device topology, plans, and inspection results must not return paths, UUIDs,
device nodes, hardware identity, labels, free-form diagnostics, or
unsanitized blocker details. `ListSourceCandidates` is the documented narrow
exception: it returns eligible Btrfs source paths and filesystem UUIDs to the
active session, but later mutation accepts only the stored, caller-bound
candidate identifier.

## Implemented API

The service owns `io.github.btrfsbackup.Manager1` on the system bus and exports
`/io/github/btrfsbackup/Manager1`. Every method returns one UTF-8 JSON document
in a D-Bus string. JSON schema versions are independent from the D-Bus
interface version.

The canonical introspection document is
`data/dbus/io.github.btrfsbackup.Manager1.xml`. It is installed under
`share/dbus-1/interfaces`, drives the generated Qt proxy used by the KDE
integration, and is checked against the daemon vtable during the architecture
tests.

`profileSchemaVersion` describes canonical profile compatibility,
`publicStatusSchemaVersion` describes `GetStatus`, `historySchemaVersion`
describes the sanitized history rows returned over D-Bus, and
`deviceStateSchemaVersion` describes `GetDeviceState`. Private persistence
schema versions are not advertised as public API versions.
`implementationVersion` reports the installed system service version for
diagnostics and partial-installation checks.

| Method | Input signature | Output signature | Result |
|---|---|---|---|
| `GetCapabilities` | `()` | `(s)` | API/schema versions, features and `readOnly: false` |
| `ListProfiles` | `()` | `(s)` | sanitized public profile array; unsupported profiles include `configuration.unsupported-schema`, `detectedSchemaVersion`, and `supportedSchemaVersion` |
| `GetStatus` | `(s profileId)` | `(s)` | public status schema 1, including operation kind, run state, source position, timing and backup freshness timestamps |
| `GetHistorySanitized` | `(s profileId, u offset, u limit)` | `(s)` | sanitized history array |
| `GetDeviceState` | `(s profileId)` | `(s)` | labels, lifecycle booleans and optional filesystem usage without storage identifiers |
| `StartBackup` | `(s profileId)` | `(s)` | accepted systemd runner start |
| `CancelBackup` | `(s profileId, s runId)` | `(s)` | accepted run-scoped cancellation |
| `ValidateTarget` | `(s profileId)` | `(s)` | completed target validation |
| `RepairTarget` | `(s profileId, b apply)` | `(s)` | accepted asynchronous offline diagnosis or guarded repair |
| `EjectTarget` | `(s profileId)` | `(s)` | completed target eject |
| `SetProfileEnabled` | `(s profileId, b enabled)` | `(s)` | transactionally enables or disables automatic activation only |
| `GetProfileDetails` | `(s profileId)` | `(s)` | profile-details schema 3 without hooks or key-file paths; source candidates expose only an opaque identifier, path and display name |
| `RegisterProfileSourceCandidate` | `(s profileId, h sourceDirectory)` | `(s)` | validates an `O_PATH` directory descriptor from an active caller and returns a caller-bound profile-source-candidate schema 1 document |
| `UpdateProfileSettings` | `(s profileId, s generation, s fingerprint, s request)` | `(s)` | changes the display name, daily limit and automatic eject policy |
| `AddProfileSource` | `(s profileId, s generation, s fingerprint, s request)` | `(s)` | adds a source from its typed candidate identifier, name and retention policy; the manager resolves the path and compares the subvolume UUID again after authorization |
| `UpdateProfileSource` | `(s profileId, s sourceId, s generation, s fingerprint, s request)` | `(s)` | changes a source name and retention policy |
| `RemoveProfileSource` | `(s profileId, s sourceId, s generation, s fingerprint)` | `(s)` | removes a source definition without deleting backup data |
| `DeleteProfile` | `(s profileId, s generation, s fingerprint)` | `(s)` | transactionally removed profile artifacts |
| `RetireUnsupportedProfile` | `(s profileId)` | `(s)` | removes an unsupported profile's managed configuration, quarantines its persistent state and history, and leaves backup data intact |
| `OpenBrowseSession` | `(s profileId)` | `(s)` | caller-bound, expiring read-only repository session |
| `RenewBrowseSession` | `(s sessionId)` | `(s)` | extends the monotonic TTL of a session owned by the caller |
| `BeginBrowseOperation` | `(s sessionId)` | `(s)` | acquires an identified, caller-owned operation lease |
| `EndBrowseOperation` | `(s sessionId, s leaseId)` | `(s)` | releases exactly one identified operation lease |
| `CloseBrowseSession` | `(s sessionId)` | `(s)` | closes a session owned by the caller |
| `ListBrowseDirectory` | `(s sessionId, s relativePath)` | `(s)` | lists regular files and directories below an owned session root |
| `ListBrowseDirectoryPage` | `(s sessionId, s relativePath, s continuationToken, u limit)` | `(s)` | lists one stable name-sorted page of up to 512 entries |
| `ListPreviousVersions` | `(s sessionId, s profileId, s sourceId, s relativePath, s continuationToken, u limit)` | `(s)` | lists one newest-first page of snapshots that contain the requested entry |
| `InspectBrowseEntry` | `(s sessionId, s relativePath)` | `(s)` | returns sanitized metadata for one entry below an owned session root |
| `OpenBrowseFile` | `(s sessionId, s relativePath)` | `(h)` | returns an already-open, read-only regular-file descriptor |
| `OpenBrowseEntry` | `(s sessionId, s relativePath)` | `(h)` | returns an authorized descriptor pinned directly to a restorable file or directory |
| `ResolveBackupCoverageByFd` | `(h entry)` | `(s)` | presentation-safe profile/source coverage for an opened local file or directory |
| `ListTargetCredentials` | `(s profileId)` | `(s)` | occupied LUKS2 keyslots with labels only for managed credentials |
| `AddTargetPassphrase` | `(s profileId, h authorization, h newSecret, s label)` | `(s)` | adds a LUKS2 passphrase through file descriptors |
| `AddTargetKey` | `(s profileId, h authorization, h key, s label, b automatic)` | `(s)` | imports and optionally activates a protected key file |
| `GenerateTargetKey` | `(s profileId, h authorization, s label, b automatic)` | `(s)` | generates a protected key without returning its bytes |
| `RemoveTargetCredential` | `(s profileId, s credentialId, h authorization)` | `(s)` | removes a managed non-automatic keyslot, never the last slot |
| `InspectStorageTopology` | `()` | `(s)` | caller-bound, sanitized device, partition, and unallocated-region snapshot |
| `InspectExistingTarget` | `(s request, h credential)` | `(s)` | opens a caller-selected LUKS2 partition read-only and returns a short-lived repository inspection |
| `BuildDevicePreparationPlan` | `(s request)` | `(s)` | revalidates topology and creates a caller-bound whole-device or existing-partition before/after plan |
| `ListSourceCandidates` | `()` | `(s)` | active-session, caller-bound mounted Btrfs candidates with source paths, filesystem identity, and a local snapshot root |
| `StartDevicePreparation` | `(s request, h passphrase)` | `(s)` | starts an asynchronous destructive device-preparation operation |
| `GetDevicePreparation` | `(s operationId)` | `(s)` | preparation state, phase, stable error and cancellation capability |
| `CancelDevicePreparation` | `(s operationId)` | `(s)` | requests cancellation before the first destructive phase |

History `limit` must be between 1 and 100 and `offset` must not exceed 10000.
Manager input files are regular, non-symlink files no larger than 1 MiB and
must not be writable by group or others. The daemon reads state for every
request, so a restart reconstructs the same visible state from current status
or durable history. Operational methods return schema-versioned
`OperationResult` documents.

API version 1.0 defines the complete public manager contract described above.
All project-owned JSON documents exposed by the manager use schema version 1,
including profiles, summaries, status, history, device state, storage usage,
operation results, profile details, browse sessions, previous-version pages,
credentials, storage topology, preparation plans, target inspections and
device-preparation status. Private persisted status, history and preparation
transactions also start at schema version 1.

Profile mutations use generation and fingerprint preconditions and republish the
complete profile atomically. Secrets cross D-Bus only through Unix file
descriptors. Storage discovery returns short-lived opaque identifiers and
sanitized presentation data; destructive work is authorized and revalidated
separately. Browse sessions and operation leases are caller-owned, bounded and
expiring. Paged directory and previous-version queries return at most 512
entries and use tokens bound to the original query. Restore clients receive
descriptors pinned to authorized entries, and local coverage lookup accepts an
`O_PATH` descriptor rather than a path string.

`RetireUnsupportedProfile` is deliberately separate from ordinary profile
mutation. It reads only the private document's integer `schemaVersion`, requires
that it differs from the supported version, fingerprints the pinned raw file,
uses the non-retained profile-deletion authorization, and repeats the pinned
read before and during the locked commit. Its managed-artifact manifest is also
opened without following symlinks, read from the pinned descriptor with a 64
KiB limit, fingerprinted before authorization, and revalidated under the same
configuration lock. The transaction removes the private and public profile
documents, the profile-specific udev rule, systemd drop-in, the manifest, and
mount units named safely by that independent manifest. Before committing those
removals, it moves the profile's
persistent state and history below
`/var/lib/btrfs-backup/retired/<profile-id>/<fingerprint-and-generation>/` and
isolates its runtime status below `/run` for deletion after the commit. A failed
configuration commit restores all three directories. It does not inspect legacy
profile fields and does not touch credentials, snapshots, or repository data.

A previous-versions page has this shape:

```json
{
  "schemaVersion": 1,
  "entries": [
    {
      "snapshotId": "2026-09-05T120000Z",
      "createdAt": "2026-09-05T12:00:00Z",
      "kind": "file",
      "size": 4096,
      "mode": 33024,
      "modifiedAt": 1788609600
    }
  ],
  "continuationToken": ""
}
```

The `target-storage-usage` feature is part of the current major-version
baseline. The device-state parent remains schema version 1 and may contain this
optional, independently versioned block:

```json
{
  "schemaVersion": 1,
  "profileId": "default",
  "targetName": "backupdisk",
  "state": "mounted",
  "connected": true,
  "unlocked": true,
  "mounted": true,
  "safeToRemove": false,
  "storage": {
    "schemaVersion": 1,
    "capacityBytes": 4000787030016,
    "usedBytes": 1280251849600,
    "availableBytes": 2720535180416,
    "usagePercent": 32,
    "measuredAt": "2026-08-30T12:34:56Z",
    "live": true,
    "spaceState": "normal"
  }
}
```

`storage` is absent when no verified live measurement or identity-matching
cache is available. `live: false` identifies the last persisted measurement;
`measuredAt` is always its UTC timestamp. `spaceState` is `normal` or
`below-configured-minimum`, calculated against the current profile. Clients
must ignore an unsupported or malformed optional storage block while retaining
valid lifecycle state. Storage presentation is enabled only when the manager
advertises the corresponding feature.

The capacity is the mounted Btrfs filesystem capacity, not block-device size.
The manager performs a live read only for an already mounted, identity-verified
target. `GetDeviceState` never unlocks or mounts a target. Cached measurements
are private, atomically stored by the runner before cleanup and rejected after
the configured target identity changes. No paths, UUIDs or device nodes cross
this API boundary.

The `mounted` lifecycle flag is true only when the mount at the configured
target path is Btrfs and matches both the configured filesystem UUID and mapper.
If another filesystem or device occupies that path, `mounted` is false and
`state` is `unexpected-mount`. In that state an identity-matching cached storage
measurement may still be present, but it is never marked as live.

The `repair-target` capability adds `RepairTarget(profileId, apply)`. `apply=false`
checks metadata only; `apply=true` may apply only the supported repair after a
successful image trial. The response is an accepted operation with an operation
ID, not a completed repair. Both modes authorize independently and bind the
worker to the inspected configuration generation and fingerprint. An idle browse
session is closed before handoff; active leases refuse the request.

`GetDeviceState` adds `readOnly` (default false for older producers) and an
optional independently versioned `repair` object:

```json
{"schemaVersion":1,"state":"repair-required","stage":"complete",
 "operationId":"repair-123","updatedAt":"2026-10-12T10:00:00Z",
 "checkExitCode":1,"metadataVerified":false,"rootsPreserved":false}
```

Repair states are `unknown`, `running`, `healthy`, `repair-required`, `unsupported`,
`repaired`, `failed`, and `interrupted`. Stages are `idle`, `preparing`, `checking`,
`saving-metadata`, `trial-repair`, `trial-verification`, `repairing`, `verifying`,
and `complete`. Exit code `-1` means no completed original check. Successful
states require a successful independent metadata check; `repaired` also requires
unchanged protected roots. This is not a file-data checksum verification.
Malformed optional repair blocks are ignored. Reports are private and bound to
profile, LUKS, Btrfs and partition identities. A `running` report without its live
exclusive worker lease is exposed as `interrupted`. `DeviceStateChanged` invalidates this report after status writes and worker lease
closure (including a crash). The read method neither starts diagnosis nor modifies
the target. Full command
logs and metadata images remain private on the host.

The `change-signals` capability advertises the event-driven invalidation
surface. Signals carry only a public profile identifier; clients obtain the
current sanitized document with the corresponding read method:

| Signal | Signature | Invalidates |
|---|---|---|
| `ProfilesChanged` | `()` | `ListProfiles`, and `GetProfileDetails` for an open profile |
| `StatusChanged` | `(s profileId)` | `GetStatus` |
| `HistoryChanged` | `(s profileId)` | `GetHistorySanitized` |
| `DeviceStateChanged` | `(s profileId)` | `GetDeviceState` |

The manager derives these signals from inotify changes to public profiles,
runtime status and private history, plus udev block events and pollable kernel
mount notifications. Clients load state once after connecting and then react to
signals; a signal received during an outstanding read must schedule a coalesced
follow-up so the last change cannot be lost. A mutating response already carries
the newly published generation. The KCM refreshes both its profile list and the
currently open profile, including changes published by the CLI.

## Method Classes

| Method | Authorization | Polkit action |
|---|---|---|
| `GetCapabilities` | none | none |
| `GetStatus` | none | none |
| `GetHistorySanitized` | none | none |
| `ListProfiles` | none | none |
| `GetDeviceState` | none | none |
| `StartBackup` | operational | `io.github.btrfsbackup.start-backup` |
| `CancelBackup` | operational | `io.github.btrfsbackup.cancel-backup` |
| `EjectTarget` | operational | `io.github.btrfsbackup.eject-target` |
| `ValidateTarget` | operational | `io.github.btrfsbackup.validate-target` |
| `RepairTarget` | administrator, active session, no retained authorization | `io.github.btrfsbackup.repair-target` |
| `SetProfileEnabled` | operational | `io.github.btrfsbackup.set-profile-enabled` |
| `GetProfileDetails` | none | none |
| `UpdateProfileSettings` | administrative | `io.github.btrfsbackup.manage-profile-configuration` |
| `AddProfileSource` | administrative | `io.github.btrfsbackup.manage-profile-configuration` |
| `UpdateProfileSource` | administrative | `io.github.btrfsbackup.manage-profile-configuration` |
| `RemoveProfileSource` | administrative | `io.github.btrfsbackup.manage-profile-configuration` |
| `DeleteProfile` | administrative | `io.github.btrfsbackup.delete-profile-configuration` |
| `RetireUnsupportedProfile` | administrative | `io.github.btrfsbackup.delete-profile-configuration` |
| `OpenBrowseSession` | repository access | `io.github.btrfsbackup.open-browse-session` |
| `RenewBrowseSession` | session ownership | none |
| `BeginBrowseOperation` | session ownership and per-session lease limit | none |
| `EndBrowseOperation` | session and lease ownership | none |
| `CloseBrowseSession` | session ownership | none |
| `ListBrowseDirectory` | session ownership and path confinement | none |
| `ListBrowseDirectoryPage` | session ownership, path confinement and continuation-token binding | none |
| `InspectBrowseEntry` | session ownership and path confinement | none |
| `OpenBrowseFile` | session ownership, path confinement and regular-file validation | none |
| `OpenBrowseEntry` | session ownership, path confinement, stored permissions and supported entry type | none |
| `ResolveBackupCoverageByFd` | repository access | `io.github.btrfsbackup.open-browse-session` |

Operational backup controls are allowed without a password from the active
local session. The profile and hooks remain root-owned, so this grants control
over an already approved backup definition, not configuration or arbitrary
code execution. Opening a read-only browse session and resolving coverage for
a local file or directory already opened by the caller are available without a
password to the active local session; inactive and remote sessions require
administrator authentication. Coverage accepts only an `O_PATH` descriptor for
a regular file or directory and resolves that pinned object inside the manager.
The manager applies the caller's UID and supplementary groups to stored mode and
POSIX ACL checks before opening repository contents. An owned session may list confined entries
and receive only already-open, read-only regular-file descriptors. The daemon rejects absolute
paths, traversal, symlinks, devices and other special files, so repository
directory permissions never need to be weakened for Dolphin. A browse
request below an accessible parent reports `NotFound` when the entry is absent.
Failure to traverse a parent reports `NotAuthorized` before the final entry is
looked up, preventing existence checks through a directory the caller cannot
traverse. KIO preserves this distinction as its native not-found and
access-denied errors. An authorized
manual eject closes idle browse sessions for that profile before it acquires the
target lease. An active browse operation returns `Busy`; other target use also
blocks eject. The installed `io.github.btrfsbackup.eject-target` policy allows
the active local session to perform this safe operation without a password:

```xml
<defaults>
  <allow_any>no</allow_any>
  <allow_inactive>auth_admin</allow_inactive>
  <allow_active>yes</allow_active>
</defaults>
```

Ordinary profile mutations share one retained administrator authorization so a
short editing session does not prompt for every save:

```xml
<defaults>
  <allow_any>no</allow_any>
  <allow_inactive>auth_admin</allow_inactive>
  <allow_active>auth_admin_keep</allow_active>
</defaults>
```

The daemon still asks polkit to authorize every mutating call. Polkit scopes the
temporary retention to the same caller, subject and action identifier. Deleting
a profile and future hook or device-provisioning operations keep distinct,
stronger actions.

## Profile Writes

Domain requests are JSON objects with an explicit allowlist and a 64 KiB size
limit. The manager loads the current private profile, checks its generation and
fingerprint, applies only the fields owned by the operation, validates the full
canonical profile, authorizes the caller, checks for a race again and publishes
all managed artifacts atomically. These methods cannot create, erase or modify
hooks, target identity, key paths or technical layout fields.

Profile writes expose `configuration.save_failed` when the transaction fails
and the previous configuration is restored. If any rollback operation fails,
it exposes `configuration.rollback_incomplete` together with the primary save
failure and per-artifact rollback diagnostics. Clients must present the latter
as an operator-actionable failure; they must not retry automatically or infer
success from any individual file because generation validation deliberately
keeps a mixed installation inactive.

## Operation Rules

These rules describe the implemented API unless explicitly marked otherwise.

- `GetHistorySanitized` uses bounded pagination and returns stable codes plus
  presentation-safe labels, never the private history document.
- `ListProfiles` returns the sanitized public profile representation only.
- `GetDeviceState` returns lifecycle, safe-removal and optional filesystem-space
  state, not device nodes or storage identifiers. Its Btrfs capacity and usage
  values are `statvfs` approximations, not chunk or qgroup accounting.
- `StartBackup`, `CancelBackup`, `EjectTarget`, `ValidateTarget`, and
  `SetProfileEnabled` re-check the selected profile and target after
  authorization; object paths or identifiers cannot stand in for
  authorization.
- `SetProfileEnabled` loads the current root-owned profile and republishes its
  managed artifacts transactionally, changing only automatic activation.
- Profile saves and deletes compare the submitted generation and fingerprint
  before authorization and immediately before commit.
- Unsupported-profile retirement derives its expected fingerprint from the
  pinned private file, checks the unsupported schema before and after
  authorization, and verifies the same fingerprint again under the profile
  lock. It accepts no client-supplied artifact paths.
- Browse sessions are bound to the unique caller bus name and UID. Their
  root-owned paths are never returned to clients; they expose only brokered
  operations and pinned descriptors, and close on request, disconnect, expiry
  or daemon shutdown.
- `StartDevicePreparation` requires separate non-retained administrator
  authorization and a caller-bound, unexpired, single-use `planId`. The KCM
  additionally requires an explicit `ERASE` confirmation. The daemon rescans
  the topology generation before authorization and revalidates the exact
  device identity and use before the first destructive command.
- Existing-partition plans execute through a partition-scoped path. The helper
  revalidates the parent identity, partition table, partition identity,
  geometry, signature and active users, then erases signatures only on the
  selected partition. It does not rewrite the partition table and ignores
  unrelated mounted siblings.
- Authorization success is not persisted by the daemon. Only polkit controls
  caching: credential management uses `auth_admin_keep` for a short sequence of
  keyslot changes, while destructive device preparation and other high-risk
  administrative actions use non-keep authorization.
- After polkit returns, the daemon verifies that the unique caller bus name is
  still owned. A disconnected caller cannot complete a pending operation.
- Operational effects compare the profile generation and fingerprint captured
  before authorization with a fresh profile read immediately before the effect.
  A change during the authorization prompt returns `Conflict`.
- `ValidateTarget` runs in `btrfs-backup-validate@.service`, acquires the normal
  profile and target leases, and restores the mount and LUKS mapper state that
  existed before validation. The unit receives the authorized generation and
  fingerprint through a root-only runtime environment file.
- Mutating methods retain the existing profile and target lock boundaries.
- Structured, secret-free audit records are appended to the root-only manager
  audit log for every operational request. Records contain the D-Bus caller UID,
  action, profile, result and the same stable error code returned to clients.
  Normal service diagnostics in journald are not the audit contract.

## Required Tests

The system API tests verify unauthenticated reads, all four change signals,
recreation of an initially absent status root, distinct action identifiers and
caller subjects, caller disappearance during authorization, profile-version
races, hook authorization, browse-session ownership and cleanup, mismatched
cancellation, malformed input and manager restart. Inactive-session behavior
and cross-action policy delegation remain packaging/system integration
concerns.
