# ns-3.24.1 + VLC module (Docker)

Builds a container with:
- ns-3.24.1 (via ns-allinone), on Ubuntu 16.04 for Python 2 / waf compatibility
- the Aldalbahias/VLC module, installed as `vlcnew` in `src/`
- two ready-to-run scratch scripts: `simple_vlc_link.cc` (a minimal 2-node
  VLC link) and `VPPMtest_reference.cc` (the module's own 4-node VLC+WiFi
  distance-sweep example)

## Build

```bash
docker build -t ns3-vlc .
```

This takes a while — the ns-3 build alone is typically 20–60+ minutes
depending on your machine, plus the second `./waf build` pass after the
VLC module is dropped in.

## Run

```bash
docker run -it --rm -v "$(pwd)/results:/opt/ns-allinone-3.24.1/ns-3.24.1/results" ns3-vlc
```

You'll land in a bash shell inside the ns-3 source tree. From there:

```bash
./waf --run scratch/simple_vlc_link
./waf --run scratch/simple_vlc_link -- --distance=3.0
./waf --run scratch/VPPMtest_reference
```

`VPPMtest_reference` writes `.dat` files (BER, SNR, goodput vs. distance)
into the current directory — `cd results` first, or edit the script's
`.open(...)` paths, if you want them to land in the mounted `results/`
volume instead of being lost when the container exits.

## Known rough edges

- **Build failures at the `./waf build` step (with vlcnew included):**
  the upstream repo has an open issue for exactly this
  (github.com/Aldalbahias/VLC/issues/4, "error will ./waf build"), never
  resolved by the maintainer. If you hit it, the fix is usually a missing
  or renamed header include inside `src/vlcnew/model/*.cc` — diff against
  ns-3.24.1's actual module layout and adjust `#include` paths.
- **The download URLs** (`nsnam.org/releases/...` and the GitHub
  `archive/refs/heads/master.zip` link) can go stale if either project
  reorganizes. If the build fails at the `wget` steps, fetch the current
  links manually and edit the `Dockerfile`.
- **This Dockerfile has not been build-tested** in the environment that
  wrote it (no outbound network access there). Treat it as a strong
  starting point, not a guaranteed one-shot build — expect to iterate on
  it once you run `docker build` and see real errors.
