# Geometry

How millions of triangles of hull, and hundreds of turrets, reach the screen.

| Document | Covers |
| --- | --- |
| [Cluster detail levels](cluster-lod.md) | Meshlets, the detail graph, culling, streaming, memory, ray tracing geometry |
| [Instancing and turrets](instancing-and-turrets.md) | Instance records, turret and barrel transforms, per-part damage states |

Both feed the visibility buffer in [renderer architecture](../renderer-architecture.md). Hull breaking is decided by [hull break-up](../../../02-simulation/defence-damage/hull-breakup.md); geometry only shows it.
