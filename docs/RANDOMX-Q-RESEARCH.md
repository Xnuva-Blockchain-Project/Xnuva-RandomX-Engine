# RandomX-Q — experimental quantum mining research

Established 29 November 2026. RandomX-Q is an internal research working name, not an official upstream RandomX version or a claim of quantum resistance.

## Scope and ownership

[Xnuva-QuantumShield](https://github.com/Xnuva-Blockchain-Project/Xnuva-QuantumShield) owns the quantum threat model and security assessment. This branch owns experimental mining puzzle design, reference implementations and classical benchmarking. The existing engine, coin dependency pins and live networks remain unchanged.

Objective: investigate whether a future proof-of-work scheme can limit economically meaningful quantum advantage while keeping commodity CPU mining accessible and ordinary node verification practical. ASIC resistance and memory hardness do not establish quantum resistance. Grover search gives a theoretical query-complexity advantage for unstructured search; reversible evaluation costs, memory access, error correction, parallelism and competing miners' block arrival times matter. No design is approved.

## Research plan

| Gate | Required evidence |
|---|---|
| RXQ-001 | Inventory pinned RandomX V2 primitives, exact memory and execution model, existing CPU baseline, independent literature and threat model |
| RXQ-002 | Reversible oracle resource estimates: logical qubits, gate counts and depth, memory/QRAM assumptions, error correction and wall-clock/energy scenarios |
| RXQ-003 | Compare existing PoW with candidate memory-hard and sequential constructions; analyse time-memory trade-offs, precomputation, amortisation, parallel search, shortcuts and adversarial verification costs |
| RXQ-004 | Separate experimental reference implementation with explicit algorithm ID and deterministic cross-platform vectors; never alter the current RandomX hash path |
| RXQ-005 | Commodity CPU, GPU and specialised-hardware cost modelling; classical benchmarks, verifier cost, memory limits and independent reproduction; separate simulations from measured hardware results |
| RXQ-006 | Independent cryptographic and consensus review, negative tests, fuzzing, resource exhaustion, seed changes and reproducible builds |
| RXQ-007 | Isolated chain-specific integration, block acceptance, recovery, historical replay and Golden Standard qualification; public proposal and explicit activation approval before any deployment |

All gates OPEN. Start with existing RandomX V2 as a comparison baseline; do not assume a larger hash, larger dataset, rotating seed or sequential dependency alone eliminates a quantum advantage. Publish assumptions and uncertainty ranges, including unfavourable results. No privileged access, IP-based mining restrictions or operator quotas are proposed.

## Non-negotiable safeguards

- Separate research branch and build targets; no floating dependency or replacement of current PoW.
- Preserve independent blockchains, historical hashes, ownership, monetary policy and existing PoS rules.
- No real mining deployment, mainnet activation, fork height, or algorithm selection authorised.
- Any future activation requires independent per-coin qualification, transparent notice and explicit approval.
- Preserve upstream licences, attribution and pinned revisions.
- Aurzola Transition Release 1 remains the immediate priority.

See [Golden Standard](https://github.com/Xnuva-Blockchain-Project/Golden-Standard-Modernisation) and the [QuantumShield threat model](https://github.com/Xnuva-Blockchain-Project/Xnuva-QuantumShield/blob/main/docs/RESEARCH.md).

## Prospective adopters

Aurzola, Denzuve, Sestovi, Duprezo, Asveru and Numoneta (NUMT, separate revival proposal). **29 November 2026 — sixth currency proposal:** [Numoneta (NUMT)](https://github.com/Xnuva-Blockchain-Project/Numoneta) is the separate proposed revival of the historical AMLToken/ABTC precursor blockchain. Preserve historical SHA256d, genesis, ledger, keys and ownership; prospective RandomX and monetary changes require independent qualification and explicit approval. No production release or activation is implied; the existing five-currency priorities remain unchanged.
