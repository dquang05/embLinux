# Process lifecycle

- **Process creation:** trace fork/exec relationships, exact-child wait/reaping, inherited descriptors, exit status and cleanup ownership. Check actual API return contracts, applicable EINTR/EOF/partial-I/O behavior, and failure paths; successful launch is not continuing health.
