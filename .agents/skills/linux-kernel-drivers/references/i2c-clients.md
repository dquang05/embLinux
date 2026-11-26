# I2C clients, transactions and state

## Bind the actual device

- Use a kernel `i2c_driver` with its bound `i2c_client` and per-device state. `/dev/i2c-*` is a user-space interface, not a file for a kernel driver to open. Check the target tree's callback signatures and matching/instantiation mechanism rather than assuming an upstream version or fixed adapter number.
- Establish the device's address format, register/command protocol, reset/power requirements and binding from its datasheet and board configuration. A matching address or ACK alone does not identify a chip. Bus clock and pin routing belong to the controller/BSP contract; a peripheral driver must not silently reconfigure a shared bus or scan arbitrary addresses.
- Select raw I2C versus SMBus operations from the protocol, then check the needed adapter functionality. Respect adapter quirks and device transfer limits; raw I2C support does not imply every length or combined-message pattern is supported.

## Preserve the wire contract

- `i2c_master_send()`/`recv()` report bytes; `i2c_transfer()` reports completed messages. SMBus helpers have operation-specific result types. Check the complete expected result, not only whether it is nonnegative.
- Specify prefixes, address/register widths, byte order, framing and STOP/repeated-START requirements. A device's control bytes count toward its applicable wire-length limit. Do not universalize a display example's 32-byte packet size or split a required combined transaction into unrelated transfers.
- A short result is not a generic byte-stream invitation to send the remaining tail: another transfer can be interpreted as a new command or change device state. Handle incomplete transactions according to the device protocol.

## Serialize state and handle uncertainty

I2C operations normally need sleepable context. The adapter serializes transfers; it does not protect driver state or a logical device operation spanning several transfers. Use an appropriate per-device lock across the required sequence and shared state changes, coordinated with retirement as described in [context and lifetime](context-and-lifetime.md).

Distinguish requested state, the last committed software state and what is known about hardware. Validate a candidate update before sending it and define when to publish its software state. Keeping an old cache after failure does not roll back bytes already accepted by hardware. Mark uncertain/unsynchronized state and expose or document recovery behavior. Status describing a successful command is different from measured physical output.

Preserve meaningful negative bus errors unless an established outward contract requires mapping them. Do not apply libc `errno` retry loops to kernel helpers or automatically retry every I2C error. Choose bounded retry/reinitialization only when duplicate side effects, partial acceptance and idempotence have been considered. Recovery may require restarting a complete protocol transaction and restoring addressing state; it is device-specific.

## Focused validation

Check actual wire buffers and result units, relevant length boundaries, NACK/short/error paths and state publication only after the intended success point. Inject failures near the beginning, middle and end of a multi-transfer update and confirm activation. Test that rejected input leaves the committed software state unchanged, that failure marks hardware uncertainty and that a later successful recovery restores the defined state.

Use [character-device I/O](character-device-io.md) when userspace issues commands or binary ioctls. Test snapshot scope and transaction/remove serialization when relevant. Host bus doubles can check sequencing and state transitions; they do not establish real ACKs, bus frequency, kernel lifetime safety or device output. Keep Kbuild results, host fixtures, kernel runtime and hardware measurements separate.

## Authoritative sources

Linux 6.1 is a baseline here; consult the actual target's headers, bindings and device documentation.

- [Writing I2C client drivers](https://docs.kernel.org/6.1/i2c/writing-clients.html): driver/client model and per-device data.
- [I2C functionality](https://docs.kernel.org/6.1/i2c/functionality.html): adapter capabilities.
- [Protocol transactions](https://docs.kernel.org/6.1/i2c/i2c-protocol.html) and [API results](https://docs.kernel.org/6.1/driver-api/i2c.html): transfer boundaries and result units.
- [Fault codes](https://docs.kernel.org/6.1/i2c/fault-codes.html): error meaning and recovery decisions.
