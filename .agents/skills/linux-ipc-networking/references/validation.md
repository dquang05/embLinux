# Contract validation

Choose relevant checks, not every check for every API: strict target build, positive exchange/data assertions, fragmented I/O, EOF/truncated and oversized frames, capacity/backpressure, peer failure, named-object collision, publication ordering, cleanup after partial startup and bounded waits. Use fresh owned fixtures, exact child/handle tracking and external execution bounds where needed. Respect unavailable facilities and task authorization; do not install packages or alter security settings as an implicit validation step.

When reclaiming or reusing named resources, test collisions during initialization and retirement; a failed peer probe alone does not establish that the resource is abandoned.

Report actual commands, source snapshot and outcomes, distinguishing static reasoning, synthetic fault injection, native runs and diagnostic evidence. Preserve unsupported platform/failure/scheduling limits. Passing finite educational tests does not establish a production protocol, universal durability or all-interleaving correctness.
