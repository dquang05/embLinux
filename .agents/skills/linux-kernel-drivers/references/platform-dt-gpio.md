# Platform, Device Tree and GPIO

## Match the device and acquire its GPIO

- Check that the intended DT node is enabled, instantiated on the expected bus and matched by the driver's compatible table. Matching text alone does not establish successful probe. Use the target tree's existing binding and subsystem conventions; retain a teaching interface when the assignment explicitly requires it.
- Match the GPIO connection identifier to the binding: `devm_gpiod_get(dev, "enable", flags)` looks for `enable-gpios`. Use NULL for an unprefixed `gpios` property only where that binding/target supports it. Do not silently rename either side or substitute a global GPIO number.
- Obtain the controller label/phandle, specifier cells, line offset, flags and pinmux requirements from the actual board tree and provider binding. A physical header pin, controller-local offset and legacy global GPIO number are different identifiers. Keep illustrative wiring assumptions explicit when no board is specified.
- Preserve acquisition errors, including `-EPROBE_DEFER` when a supplier is not ready; `dev_err_probe()` is useful where available. Treat a required GPIO as required; an optional acquisition returning NULL is not a usable descriptor. Acquisition/release and per-device state still follow [context and lifetime](context-and-lifetime.md).

## Logical values, readback and execution context

- Descriptor values are logical asserted/deasserted states. `GPIOD_OUT_LOW` initializes logical zero; an active-low mapping can make that physical HIGH. Apply polarity once through the descriptor API. Use raw accessors only when the interface deliberately requires physical-level semantics.
- Check `gpiod_cansleep()` and the callback context. A sleepable path can use `_cansleep` accessors, including for non-sleeping providers; a controller requiring sleep cannot use the atomic accessors. Move work to a suitable context if needed. Rejecting all sleeping providers is a specific interface limitation, not a general platform-driver rule.
- When readback is required, sample through the appropriate accessor rather than returning the last command. Check the target API's return convention and propagate failures. Provider readback capability varies; a returned logical value is not universal proof of the measured voltage or LED illumination.

## Validate overlays at the appropriate level

1. **Preprocess and compile:** use the project's DT build pipeline. C-style includes and GPIO constants need preprocessing with the appropriate binding headers before `dtc`; plain `dtc` does not perform that preprocessing. Inspect diagnostics instead of suppressing them to produce a blob.
2. **Resolve references:** for overlays using external labels, check the required base-tree symbols and overlay fixups (normally generated with `-@`). An overlay can compile while its controller label is absent from the intended board tree. When useful, apply it with `fdtoverlay` to a disposable copy and inspect the resulting compatible, status and GPIO cells. A synthetic base tests fixture resolution, not the real board's topology.
3. **Check bindings:** where relevant and supported, validate against the target tree's schemas using its DT validation tools. Schema checks complement compilation; they do not establish pin availability, pinmux or wiring. Do not require a new binding schema for every small assignment.
4. **Observe runtime/hardware separately:** report successful probe, device interface operation, polarity/readback and electrical behavior only when actually observed on the authorized target. DT compilation or offline application alone establishes none of these.

Keep probe/unbind concurrency and open-file lifetime in the shared lifecycle reference. Board pins, naming, blink cadence and deployment commands belong in the target project rather than this reusable workflow.

## Authoritative sources

These Linux 6.1 references provide a versioned baseline; check the matching target tree for changed APIs and bindings.

- [GPIO mappings](https://docs.kernel.org/6.1/driver-api/gpio/board.html): connection identifiers and DT properties.
- [GPIO consumer API](https://docs.kernel.org/6.1/driver-api/gpio/consumer.html): logical polarity, access context and provider limitations.
- [Overlay notes](https://docs.kernel.org/6.1/devicetree/overlay-notes.html): base-tree symbol resolution and live-tree changes.
- [Binding schemas](https://docs.kernel.org/6.1/devicetree/bindings/writing-schema.html): binding validation, distinct from hardware behavior.
