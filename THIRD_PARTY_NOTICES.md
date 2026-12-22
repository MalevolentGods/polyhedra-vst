# Third-Party Notices for Polyhedra

Polyhedra is licensed under the GNU Affero General Public License v3.0 only
(see the accompanying `LICENSE` file). It incorporates third-party material
under the terms listed below.

## Mutable Instruments "eurorack" — Elements module (MIT)

Polyhedra's synthesis core incorporates the `elements/` module from the
Mutable Instruments `eurorack` repository
(https://github.com/pichenettes/eurorack), vendored unmodified at commit
`f4cfa7697095a28d292bff758beb51deb49b5a86`
(`third_party/elements-pristine/`).

Copyright 2014 Emilie Gillet.

The original sources state:

> Permission is hereby granted, free of charge, to any person obtaining a copy
> of this software and associated documentation files (the "Software"), to deal
> in the Software without restriction, including without limitation the rights
> to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
> copies of the Software, and to permit persons to whom the Software is
> furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in
> all copies or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
> IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
> FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
> AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
> LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
> OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
> THE SOFTWARE.
>
> See http://creativecommons.org/licenses/MIT/ for more information.

## Mutable Instruments "stmlib" (MIT)

Support code from the Mutable Instruments `stmlib` repository
(https://github.com/pichenettes/stmlib), vendored unmodified at commit
`e3bd7c9cc00e4364166f9905c0509b6ffd0535ec`
(`third_party/stmlib-pristine/`).

Copyright 2012 Emilie Gillet. The same MIT permission statement quoted above
applies to these sources.

## Steinberg VST3 SDK

Portions of the plugin shell interfaces derive from the Steinberg VST3 SDK
(`third_party/vst3sdk/`), used for the VST3 plugin format. See
`third_party/vst3sdk/LICENSE.txt` (and the notices therein) for the SDK's
licensing terms, which include the Steinberg MIT-style license for the
`base/`, `pluginterfaces/`, and `public.sdk/` trees.

## JUCE

The editor uses the JUCE framework (`third_party/JUCE/`), licensed under the
GNU Affero General Public License v3 (see `third_party/JUCE/LICENSE`).

## Radix / PID hashes

Dependency commit pins and toolchain versions are recorded in
`cmake/Dependencies.cmake` and verified by `scripts/verify-pins.py`.