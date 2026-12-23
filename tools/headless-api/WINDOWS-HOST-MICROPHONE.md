# Windows host microphone: implementation status

This branch adds an **unconnected host capture component**, not a working VM
microphone. It uses the default multimedia recording device in WASAPI shared
mode, so it does not reserve the device exclusively. The selected endpoint is
resolved once when opening a stream; unexpected device removal ends that stream.
The component does not write or send samples and nothing calls it in the app.

The existing Windows mechanism does the reverse: appsandbox-audio uses WASAPI
loopback on the guest playback endpoint, sends it over Hyper-V socket service
0004, and the host viewer plays it. A playback endpoint is not an eCapture
microphone endpoint and cannot become one by reversing the socket. The guest
VAD exposes render only; see tools/vad/renderendpoints.h and the capture check
in tools/vad/wavminiport.cpp.

For actual end-to-end redirection:

1. Add a signed WaveRT capture endpoint in the Windows guest driver with its
   own endpoint and format list. Continue to expose the existing playback
   endpoint without changing guest defaults.
2. Feed a bounded, per-VM capture ring through a separate host-to-guest
   transport and guest agent bridge. Validate direction, sizes and negotiated
   format; drop stale frames and use silence on underrun or disconnect.
3. Add per-VM opt-in, default off and visible while active. Authenticate the
   transport, require a ready guest input, never log samples, and shut off
   capture immediately on revocation, guest disconnect or shutdown.
4. Test with the production guest signing and Secure Boot posture unchanged:
   confirm Windows enumerates a capture input, confirm two local WASAPI
   shared clients can use the host mic concurrently, and verify silence and
   host capture teardown after disabling sharing.

The included host_microphone_test only exercises early cancellation and invalid
parameters. It never opens a microphone, and does not validate live device
concurrency, transport, or guest capture.
