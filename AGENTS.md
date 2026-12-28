# Working rules

- Never guess. Addresses, struct offsets, host interface values and Apple behaviour come from the eApp SDK's `firmware/osos-2.0.5.h`, Ghidra, the emulator or hardware. If you cannot find it, say so.
- Ports and apps name every Apple address, register, struct offset and constant through `firmware/osos-2.0.5.h`. Never write one as a number. Upstream code fetched at build time keeps its own values.
- A missing name goes to [RepriseOS/reversing](https://github.com/RepriseOS/reversing) first, as its `docs/symbols.md` describes. It reaches this repository with the next eApp SDK update in `eapp-sdk.lock`.
- `python3 "$SDK/firmware/names.py" --header "$SDK/firmware/osos-2.0.5.h" --allow names.allow games apps tools` lists values written as numbers. CI runs it. `names.allow` lists the upstream code a build fetches into `games/*/vendor`.
- Verify in the emulator before saying a change works. Use `ipodvm` from the emulator repository. Quit only VMs you launched.
- Report measurements, progress and open problems in the conversation. Never in committed files.
- Never commit Apple firmware bytes, decrypted images, disk images or game files that are not ours to share.
- Keep the change to what was asked. Put unrelated findings in the conversation.
- Commit and push only when asked. No generated-by trailers in commit messages.
