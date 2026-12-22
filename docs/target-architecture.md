# BioSim target architecture

**Status** Proposed

BioSim exposes one public HTTP entry point through **KrakenD**. KrakenD sends live simulation traffic to a BioSim Nginx instance and historical event traffic to a separate event-store Nginx instance. The viewer can use both APIs on the same origin. Direct API clients and MCP tools use the same routes.

## Components and traffic

```mermaid
flowchart LR
    Browser[Web viewer] --> Gateway[KrakenD]
    Client[HTTP API client] --> Gateway
    Agent[Agent] --> MCP[MCP server]
    MCP --> Gateway
    Gateway --> LiveNginx[BioSim Nginx]
    Gateway --> EventNginx[Event-store Nginx]
    LiveNginx --> Assets[Viewer assets and live frames]
    LiveNginx --> Supervisor[Python supervisor and control API]
    Supervisor -->|Private Unix socket| Sim[BioSim4]
    Sim --> Assets
    Sim -->|Dapr pub/sub API| BiosimDapr[BioSim Dapr sidecar]
    BiosimDapr --> Kafka[(Kafka)]
    Kafka --> StoreDapr[Event-store Dapr sidecar]
    StoreDapr -->|Subscription callback| Store[Go biosim-event-store]
    Store -->|Dapr State API and read binding| StoreDapr
    StoreDapr --> DB[(PostgreSQL)]
    EventNginx --> Store
```

| Component | Responsibility |
| --- | --- |
| KrakenD | Owns public routing and common ingress policy. It routes the viewer assets, JPEGs, and JSON responses to the appropriate Nginx instance and preserves command acknowledgements and cache headers. |
| BioSim Nginx | Serves the viewer, live JPEGs, and `status.json`. Proxies simulation command and status requests to the Python supervisor. |
| Python supervisor and BioSim4 | The supervisor owns process lifecycle and sends commands over the private socket. BioSim4 applies commands between steps, renders live frames, and produces completed-boundary events. |
| BioSim Dapr sidecar and Kafka | The sidecar publishes event batches through Dapr pub/sub. Kafka retains them for independent consumers and replay. |
| Event-store Dapr sidecar and Go service | The sidecar delivers batches to the Go subscriber. The service validates them, writes through Dapr, acknowledges after persistence, and exposes the event read API. |
| PostgreSQL | Holds durable event batches and SQL views for run, generation, context, and event queries. |
| Event-store Nginx | Proxies the public event read routes to the Go service. The Dapr subscription callback uses the internal service connection. |
| Viewer and MCP server | The viewer consumes simulation and history endpoints. The MCP server adapts those HTTP APIs into tools for agents. A local stdio MCP server sends its upstream HTTP requests through KrakenD. |

`web-platform` owns the Compose deployment, gateway and proxy configuration, Dapr components, and Kafka and PostgreSQL volumes. The `biosim4`, `biosim-viewer`, and `biosim-event-store` repositories own their respective application code and contracts.

## Public routes

These are proposed gateway routes. The live routes follow the existing viewer paths.

| Route | Destination | Purpose |
| --- | --- | --- |
| `GET /` and viewer assets | BioSim Nginx | Load the browser UI. |
| `GET /frames/*` | BioSim Nginx | Read the live status and completed JPEGs. |
| `GET /api/simulation`, `POST /api/simulation/{action}` | BioSim Nginx | Inspect and control the active simulation. |
| `GET /api/v1/runs`, `GET /api/v1/runs/{runId}` | Event-store Nginx | Discover recorded runs and inspect their execution, build, and run metadata. |
| `GET /api/v1/runs/{runId}/events` | Event-store Nginx | Page through stored events in sequence, with filters such as event type or step range. |
| `GET /api/v1/runs/{runId}/generations`, `GET /api/v1/runs/{runId}/contexts/{revision}` | Event-store Nginx | Retrieve generation metrics and the context used to produce them. |

KrakenD is the only service with a host-facing application port. Both Nginx instances, their upstream services, Kafka, PostgreSQL, and the Dapr interfaces use private Compose networking. For shared deployments, apply authentication at ingress and authorize event reads separately from simulation commands. Scope the event read API to the callers and runs they are allowed to access.

## Durable ingestion and reads

BioSim publishes a batch once the recorded boundary completes. The Go subscriber persists the batch through the Dapr State API with a stable key so redelivery writes the same logical record. It acknowledges the message after PostgreSQL confirms the write. The live viewer can already be displaying a completed step while Kafka delivery or the database write is pending. The history API serves committed records and can report the latest recorded sequence for each run. [Event contract and durability policy](decisions/0002-simulation-events-and-analytics.md)

For the first read implementation, use a separate Dapr PostgreSQL output binding with read-only access to the analytics views. Keep parameterized queries in the event store's read adapter and expose bounded, cursor-paginated responses. The viewer can correlate a recorded event with a live frame using the run ID and completed step sequence. Kafka publishing and database connections remain configured through the Dapr sidecars.

## Verification

Verify a fixture event through Dapr and Kafka, its durable write into PostgreSQL, and its readback through KrakenD and the event-store Nginx. Replay the fixture and confirm it appears once. Verify that viewer assets, frames, and cooperative controls still work through the BioSim Nginx route. [Simulation command contract](decisions/0001-simulation-command-flow.md)
