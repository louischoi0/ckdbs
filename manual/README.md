# KDS Manual

The user-facing manual, one section per audience, each verified against
code rather than specs. Engine internals live in `docs/`; the engine-wide
gap list is `docs/inflight/known-gaps.md`.

| Section | Covers |
|---|---|
| [SQL reference](sql/sql.md) | Everything a client can say in SQL: DDL, types, DML, SELECT, transactions, introspection, deliberate refusals, exact error surfaces |
| [Server manual](server/server.md) | Building, running, the full config-key table, operating, what a restart loses |
| [Backup and restore](server/backup-restore.md) | Backups, the WAL archive, restore to a point in time |
| [Warm standby](server/standby.md) | A second server that follows the archive, what a failover loses, how to promote it |
| [Client manual](client/client.md) | The wire protocol, reply shapes, error/retry rules, bundled client tools, writing your own client |
| [Cabin controller manual](cabin-controller/cabin-controller.md) | The Cabin controller and its view, the decay score it reads, the page epoch, why nothing moves a tuple |
