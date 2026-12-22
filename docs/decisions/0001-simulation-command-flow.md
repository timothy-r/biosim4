# ADR 0001 · Control a running BioSim simulation

**Status** Proposed

**Date** 2026-12-05

## Context

Nginx serves the viewer and proxies its control requests to the Python supervisor inside the BioSim container. The supervisor starts and replaces the simulator subprocess. It pauses and resumes the process group with OS signals. This supports live viewing, and the supervisor can also shut down the subprocess when the service stops. BioSim currently has no way to acknowledge a pause at a completed step, advance one step on demand, or accept a settings change from a client. The three Altruism settings already reload from the INI at generation boundaries.

The browser, direct API clients, and an MCP server need the same command semantics. CLI runs should still work with an INI file and no server.

## Options

| Option | Benefits | Costs |
| --- | --- | --- |
| Extend the Python supervisor with signals and command files | Small change to the current deployment | Signals can suspend workers mid-step. A command-file protocol needs its own ordering, acknowledgement, and recovery rules. |
| Put a public HTTP API inside BioSim | One network hop and a direct route to simulation state | BioSim would own HTTP serving and public API security as well as its simulation loop. |
| Keep the HTTP gateway and use a private connection to BioSim | The gateway can serve all clients while the simulation loop owns when commands take effect | Adds an internal protocol and requires coordination between the gateway and the subprocess. |
| Use a message broker for commands | Supports independently deployed workers and can retain commands across outages | Adds infrastructure, queue management, and rules for commands that outlive the run they target. |

## Proposed decision

Keep the Python supervisor as the HTTP gateway and process owner. Give BioSim a typed command queue in the application layer. A local Unix domain socket is the first transport candidate because the gateway and simulator share a container. Put socket I/O in an adapter that can be enabled for viewer runs. Keep the socket private to the service and use bounded requests and a bounded queue.

```mermaid
flowchart LR
    Browser[Web viewer] --> API[HTTP API in Python gateway]
    Client[Direct API client] --> API
    Agent[Agent] --> MCP[MCP server]
    MCP --> API
    API --> Queue[Private socket and command queue]
    Queue --> Sim[BioSim simulation loop]
    API --> Supervisor[Start or replace BioSim process]
```

### Command transport and broker migration

The application queue is the transport boundary. The proposed Unix socket adapter submits typed commands to that queue. A broker consumer can replace that adapter later and submit the same commands to the same queue. Both transports use the atomic step contract below. BioSim validates each command against the current run and decides at the step boundary when it takes effect.

A broker consumer must preserve command order within each run and retain the command ID and expected run ID. Use the command ID to handle duplicate deliveries and the expected run ID to reject delayed commands targeting a run that has already ended. A broker delivery acknowledgement confirms delivery. The application reports separately when the command takes effect. The viewer, direct API clients, and MCP tools can all use the same HTTP API with either transport.

### Atomic step contract

A simulation step is the smallest externally visible unit of progress. While it runs, every client sees the last completed step. A rendered frame represents one completed step.

1. Before starting a step, BioSim takes the pending commands in queue order, validates them against the current run, and applies accepted context changes. It captures one context for the step, including its settings, parameters, and active challenge.
2. All work for that step uses the captured context. Requests arriving after the queue is taken wait for the next boundary. The command receipt can report that a request is queued while the published simulation position stays at the last completed step.
3. When all workers and step work are finished, BioSim publishes the completed state. On the final step of a generation, complete its generation transition using the same captured context before publishing the boundary. A settings change applied before the next step can first affect selection when a step using that context reaches a generation transition.

The queue cutoff determines which step a change belongs to, including when requests arrive close to a boundary. While paused, accepted changes can wait for the next Resume or Step once. Settings that require a new run are validated against the start configuration.

| Command | Proposed behavior |
| --- | --- |
| Start | The supervisor launches a new run from the selected configuration, with a new run ID. |
| Pause | BioSim finishes its current step, then holds the run at a safe boundary. |
| Resume | BioSim continues the same run from that boundary. The viewer can label its primary button Resume while paused. |
| Step once | While paused, BioSim advances one step and publishes its frame before pausing again. A last step also completes the normal generation transition. If the run ends, report its terminal state. |
| Stop | BioSim stops cooperatively at a safe boundary and reports its terminal state. The supervisor retains a termination fallback for an unresponsive process. |
| Restart | The supervisor ends the current run and launches its replacement with a new ID. |
| Change settings | BioSim queues a patch for the next step, validates it at the boundary, and reports the step and settings revision when applied. Start with the three Altruism parameters. |

Use a command ID and the expected run ID for commands targeting an active run. Serialize conflicting commands and acknowledge the point at which each takes effect. For asynchronous requests, return HTTP `202 Accepted` with a command-status URL. A retry with the same idempotency key and request should return the original command result. Apply the same validation and write permissions to browser, API, and MCP calls. A remote deployment needs authentication and authorization for state-changing commands. [RFC 9110 §15.3.3](https://www.rfc-editor.org/rfc/rfc9110.html#section-15.3.3)

Keep runtime settings patches scoped to the run. Use the INI as the baseline and let an explicit runtime override take precedence for the affected field until cleared or the run ends. A restart loads the INI again. Bring the existing INI reload path into the same boundary model. Scheduled `@generation` values should enter the context before the first step of that generation. Today BioSim can reload before choosing parents at the end of the outgoing generation, so cover that timing change in the migration tests.

Implement MCP as a thin adapter over the HTTP API, with typed tools for status and supported commands. Use stdio for a local MCP server first and consider Streamable HTTP for shared deployment. Command outcomes and settings revisions should correlate with the [simulation event history](0002-simulation-events-and-analytics.md). [MCP transport specification](https://modelcontextprotocol.io/specification/2025-11-25/basic/transports)

## First implementation and revisit criteria

Start with pause and resume at a completed-step boundary, with all workers parked before BioSim acknowledges the pause. Verify with one and multiple workers, then add Step once, Stop, and Altruism setting edits. Test an edit arriving during a step and during the final step of a generation, a stale run ID, retried commands, and a restart while a request is pending. Revisit the socket transport if the gateway and simulator need to run on different hosts. Consider a broker if commands need durable routing across multiple workers or hosts.
