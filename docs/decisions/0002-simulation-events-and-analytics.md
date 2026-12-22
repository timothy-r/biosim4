# ADR 0002 · Publish simulation events and store them for analytics

**Status** Proposed

**Date** 2026-12-05

## Context

BioSim writes a rolling set of JPEGs and atomically replaces `status.json` with the latest frame, run state, and generation statistics. The epoch log includes a generation's parent-pool count, genetic diversity, mean genome length, and murder count. It is a text file that can be truncated when generation zero is logged again. To compare experiments, we need queryable history with the conditions of each run, the settings in effect at each transition, and the selection outcomes.

## Options

| Option | Benefits | Costs |
| --- | --- | --- |
| Append JSON Lines and import into a database | Portable raw history, simple first writer, and easy replay | Analytics lag the live run. Importing needs checkpoints, deduplication, rotation, and recovery. |
| Store typed events in SQLite on a local volume | Transactional writes and SQL queries without a separate database service | Ties history to the simulator host and provides no independent delivery or replay path for consumers. [SQLite WAL](https://www.sqlite.org/wal.html) |
| Write directly to PostgreSQL | Shared SQL database with typed event tables | Couples event publication to database availability and leaves other consumers to read from the database. |
| Publish through Dapr to Kafka and consume into PostgreSQL | Retained events can be replayed and multiple consumers can progress independently. Both apps use Dapr APIs. | Requires a broker, database, sidecars, and delivery and retention policies. |
| Index events in Elasticsearch | Convenient for searching large volumes of event documents and exploratory dashboards | Adds an indexing service. Prefer it as a derived index if search becomes a distinct requirement. [Elastic documentation](https://www.elastic.co/docs/products/elasticsearch) |

## Proposed decision

Publish typed BioSim events through Dapr pub/sub to a containerized Apache Kafka broker. Run a separate containerized Go service, `biosim-event-store`, that receives the events through its own Dapr sidecar and persists them to containerized PostgreSQL. `web-platform` owns the Compose services, sidecars, persistent volumes, and Dapr component configuration. The BioSim app owns event creation. The Go service owns validation and durable recording. [Dapr sidecars](https://docs.dapr.io/concepts/dapr-services/sidecar/) · [Dapr Kafka pub/sub](https://docs.dapr.io/reference/components-reference/supported-pubsub/setup-apache-kafka/)

Use the Dapr State API with the PostgreSQL v2 state component for the first implementation. Both apps can use local Dapr APIs without importing Kafka or PostgreSQL drivers. Store each completed boundary's event batch as one JSON value, and expose its events through PostgreSQL views for SQL analytics. Keep the SQL that reads the component's storage format with the database setup. If typed table inserts become a requirement, evaluate Dapr's PostgreSQL output binding and keep any storage-specific SQL in the persistence adapter. [Dapr PostgreSQL state store](https://docs.dapr.io/reference/components-reference/supported-state-stores/setup-postgresql-v2/) · [Dapr PostgreSQL output binding](https://docs.dapr.io/reference/components-reference/supported-bindings/postgresql/)

```mermaid
flowchart LR
    Sim[BioSim application] --> Pub[BioSim Dapr sidecar]
    Pub --> Kafka[(Kafka event topic)]
    Kafka --> Sub[Event store Dapr sidecar]
    Sub --> Go[Go biosim-event-store]
    Go -->|Dapr State API| Sub
    Sub --> DB[(PostgreSQL event history)]
    DB --> Analytics[SQL analytics and exports]
    Sim --> Live[Latest status snapshot]
    Sim --> Frames[JPEG frames]
    Live --> Viewer[Web viewer]
    Frames --> Viewer
```

Keep `status.json` and JPEGs as the live-view path. Store run lifecycle and per-generation events by default. Add sampled or opt-in detailed telemetry when an experiment calls for it. Give a future live stream a cursor over the stored history so consumers can catch up after reconnecting.

### Publication boundary

The [atomic step contract](0001-simulation-command-flow.md#atomic-step-contract) governs every simulation output. While BioSim processes a step, the viewer, API, MCP tools, and analytics readers see the last completed position. Stage metrics and events produced during the step and release them at completion. Give the completed step a position and context revision that can be shared by the frame, status, and events. A step may lack a rendered JPEG when image output is throttled, and analytics can still record its boundary events. A command can report that it is queued before it takes effect. A setting's applied event identifies the first step using the new context.

## Initial event data

Every event carries an envelope that identifies its source, the completed state it describes, and the context that produced it. Its payload records the observation or outcome specific to that event. Analytics can resolve the exact settings used at the time through the event's historical context record.

| Identifier | Scope |
| --- | --- |
| `execution_id` | A UUID generated by BioSim once at application process startup, independently of the simulation's random seed. All runs and events from that process share it. Launching a replacement process generates a fresh UUID. |
| `biosim_version_id` | An immutable code identifier embedded at build time. Use the full source commit for clean Git builds and a fingerprint of the actual source for modified or unversioned builds. Launches of the same executable report the same value. |
| `run_id` | Identifies one simulation run and is shared by event records, frame status, and command responses. A new run gets a fresh ID, including when a future implementation starts it within the same process. |

Generate the execution UUID and UTC start time at application startup. Include both in the initial run event batch so the consumer can persist execution metadata with the run and analytics can group by process launch or code version. Keep the event schema version independent so readers can interpret older payloads.

### Event envelope and context

| Metadata | Meaning |
| --- | --- |
| `schema_version`, `event_type` | How to interpret the envelope and payload. |
| `execution_id`, `biosim_version_id`, `run_id` | The BioSim process, source version, and simulation run that produced the event. |
| `event_sequence`, `occurred_at_utc` | Order within the run and the time the observation or outcome occurred. Use `(run_id, event_sequence)` as the unique event key. |
| `step_sequence`, `generation`, `step`, `reset_index` | The completed step being described. The step sequence increases across the whole run, including when extinction resets generation and step numbers. Several events can describe the same completed step. |
| `context_revision` | Reference to the immutable context used to produce the step. Store each revision once per run, with the active challenge and its parameters, effective simulation settings, and world configuration. Keep those revisions for as long as their events are retained. |
| `run_state`, `frame_ref` | Run state at the event boundary and the matching rendered frame when one is published. The viewer and event history can join by run ID and step sequence even when the rolling JPEG has expired. |

Lifecycle events before the first step carry the initial context and a null completed position. Lifecycle events between steps reference the last completed position. For settings changes, record the target revision and first effective step in the payload, so readers can distinguish the latest observed state from the context intended for the next step.

Persist the boundary state relevant to each event, such as measured population and diversity, the outcome of parent selection, or a configuration change. An experiment that needs per-agent state can opt into a dedicated snapshot event tied to the same completed-step identity.

### Event payloads

| Event | Initial details |
| --- | --- |
| Run started | Effective configuration, deterministic mode and seed if available, initial challenge and settings revision, and predecessor run for a restart |
| Generation completed | Population size, genetic diversity with comparison method and sample size, mean genome length, and murder count |
| Parent selection completed | Challenge and effective settings revision, distinct selected parent count, and total parent-pool entries. For Altruism, include eligible candidates, sacrifices, and matches. Repeated matches can create multiple entries for one parent. |
| Settings applied | Changed values, settings revision, first effective generation and step, and command ID when a client initiated the change |
| Run state changed or population reset | Run state or reset reason, final or effective position, and command ID where applicable |

A generation can span multiple context revisions if settings change between steps. Aggregate events should identify the step or range of steps measured and any context revisions that contributed to the result. Parent selection uses the captured context of the step that completes the generation. Store commonly queried fields such as generation, diversity, and parent counts in typed columns or a typed projection, with versioned payloads for challenge-specific details.

## Durability and rollout

Publish one message per recorded boundary with the batch of events in sequence. Use `run_id` as the Kafka partition key so batches for a run go to the same partition, and give the event store its own consumer group. Keep batch membership, sequence numbers, and payloads fixed across publish retries. If publication fails after a bounded retry in a recorded run, report the failure at the boundary and stop the run. [Kafka partition keys in Dapr](https://docs.dapr.io/reference/components-reference/supported-pubsub/setup-apache-kafka/#partition-key)

Dapr delivers messages at least once. The Go service writes a batch under a stable key derived from `run_id` and its first `event_sequence`, then acknowledges delivery after PostgreSQL confirms the write. A redelivery of the same batch uses the same key. Retain Kafka events long enough for recovery and replay, and route invalid batches to a dead-letter topic for inspection. Reconcile open runs after confirming their process has exited, and use event sequences to detect gaps. If a crash can lose a completed but unpublished batch, a publisher outbox would be the next durability improvement. [Dapr delivery and dead-letter topics](https://docs.dapr.io/developing-applications/building-blocks/pubsub/pubsub-overview/)

Start with a Compose test that delivers a fixture event through Dapr and Kafka to the Go subscriber and queries the stored event in PostgreSQL. Exercise consumer restarts, redelivery, and a temporary database outage. Then publish BioSim lifecycle and generation events. Verify execution UUIDs and code version IDs across launches, and compare the stored data and seeded trajectory against the existing epoch log. The current epoch logger advances the simulation's random stream when it logs successfully, so preserve that behavior during the migration and give new sampled metrics their own random stream. Cover extinction, settings changes at a boundary, and interrupted runs before adding Altruism selection details and [command outcomes](0001-simulation-command-flow.md).
