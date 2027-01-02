# Architecture Decisions

This document records important architectural choices when the reasons behind
them will be useful later.

Add a decision when it affects several parts of the system, limits future
choices, or is likely to be questioned again after the original context has
been forgotten. Routine implementation choices belong in the code or in a
pattern.

Each decision should include:

- a title, date, and status.
- the situation that required a choice.
- what we decided.
- the alternatives we considered.
- the good and bad consequences.
- links to related principles, patterns, and older decisions.

An accepted decision is part of the project's history. If the decision changes,
add a new entry and mark the old one as superseded instead of rewriting it.

## Scene nodes own light transforms

Recorded: 2026-11-01. Status: Accepted.

Light position and direction come from the owning scene node rather than separate
light fields. This keeps hierarchy updates consistent, but moving a light also
moves other components and descendants attached to that node.

Related: [Make it clear who is responsible](principles.md#make-it-clear-who-is-responsible),
[Asset Flow](asset-flow.md).

## GPU resource wrappers preserve validity after moves

Recorded: 2026-11-01. Status: Accepted.

Typed GPU buffer and texture-target wrappers copy reference-counted handles when
moved. This keeps both objects usable, at the cost of reference-count operations
and retaining the source’s resource reference. Consuming staging buffers are
excluded.

Related: [Make invalid states unrepresentable](principles.md#make-invalid-states-unrepresentable),
[Copy and move behavior](conventions.md#copy-and-move-behavior).

## Samples share one app root across native and browser builds

Recorded: 2026-12-18. Status: Accepted.

Each sample owns its source under `samples/<Name>/` and uses
`samples/<Name>/runtime/` as its app root. Native debugger launches use that
working directory. Browser builds copy their HTML, JavaScript, WebAssembly,
and emitted worker/debug companion files into the same directory. Asset paths
such as `textures/Ant.*` therefore resolve from the same root on both platforms.

Samples share the root CMake build, dependencies, support code, and
[`browser shell`](../../samples/browser-shell.html). Native executables remain
in the build directory. The root build creates the runtime directories, but
assets are supplied separately. It does not copy raw Sponza or preload images
into the browser virtual filesystem.

Runtime directories are ignored by Git. Asset tracking and distribution will
be established separately. Viewer expects its cooked bundle and textures under
`runtime/main_sponza/`. A fresh checkout needs the appropriate sample assets
before those samples can run correctly.

Both native and browser sample outputs use a per-sample directory under the
configuration's build directory: `build/<toolchain>/<Config>/<Name>/`. After
linking a browser sample, the build copies that entire output directory into
its app root. This includes any worker/debug companion files without separate
file-discovery rules. If staged outputs are deleted, force a relink to restore
them. One app root holds the most recently staged configuration, so Debug and
Release must not be staged there concurrently.

We chose sample-owned app roots over the previous shared `resources/` directory
or assets copied beside build outputs. This keeps each sample's runnable content
together and prepares it for eventual extraction into an application repository,
at the cost of separately provisioning assets and sharing one staging destination
across build configurations.

Related: [Make it clear who is responsible](principles.md#make-it-clear-who-is-responsible),
[Asset Flow](asset-flow.md), [sample build rules](../../CMakeLists.txt).

## Scene textures require cooking

Recorded: 2027-01-02. Status: Accepted.

Scenes can be constructed in C++, imported from glTF, or loaded from resource
bundles. They share one texture preparation contract: textures must be cooked
before use.

Source textures use their original filenames, such as `textures/brick.png`.
Runtime textures use logical names, such as `textures/brick.*`. At runtime, the
loader selects a cooked variant supported by the hardware.

This keeps scene texture loading consistent across scene sources and hardware,
at the cost of a cooking step before assets can be used. Applications must
supply the cooked variants needed by their target hardware.

The [sample response files](asset-flow.md#cooking-assets) define current asset paths.

Related: [Make it clear who is responsible](principles.md#make-it-clear-who-is-responsible),
[Asset Flow](asset-flow.md).
