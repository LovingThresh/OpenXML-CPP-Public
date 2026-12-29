// In-memory DOCX operations need no filesystem or standard streams. Fail
// descriptor requests explicitly (WASI Preview 1 BADF) instead of faking I/O.
const badDescriptor = () => 8;

export function instantiateWord(module: WebAssembly.Module): WebAssembly.Instance {
  const view = () => new DataView((instance.exports.memory as WebAssembly.Memory).buffer);
  const wasi = {
    fd_close: badDescriptor,
    fd_read: badDescriptor,
    fd_seek: badDescriptor,
    fd_write: badDescriptor,
    // libc queries TZ. There are no host environment variables in a worker.
    environ_sizes_get(count: number, size: number) {
      const out = view();
      out.setUint32(count, 0, true);
      out.setUint32(size, 0, true);
      return 0;
    },
    environ_get: () => 0,
    clock_time_get(clock: number, _precision: bigint, out: number) {
      if (clock !== 0 && clock !== 1) return 28; // INVAL
      const ms = clock === 0 ? Date.now() : performance.now();
      view().setBigUint64(out, BigInt(Math.floor(ms)) * 1000000n, true);
      return 0;
    },
  };
  // Full 3-domain WASI builds reference unlink/rmdir/rename inside host-only save/spill
  // paths; fail cleanly with -ENOSYS (-38) in pure in-memory hosts.
  const noSys = () => -38;
  const instance = new WebAssembly.Instance(module, {
    wasi_snapshot_preview1: wasi,
    env: {
      __syscall_unlinkat: noSys,
      __syscall_rmdir: noSys,
      __syscall_renameat: noSys,
    },
  });
  if (typeof instance.exports._initialize !== "function") throw new TypeError("Expected a WASI reactor");
  instance.exports._initialize();
  return instance;
}
