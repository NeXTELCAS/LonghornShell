// Inflate an isolated, size-bounded ZIP entry. No filesystem access.
const std = @import("std");
const flate = std.compress.flate;
export fn jade_decode(input: [*]const u8, n: usize, output: [*]u8, size: usize, method: u32, crc: u32) c_int {
    const data = input[0..n];
    const out = output[0..size];
    if (method == 0) {
        if (n != size) return 0;
        @memcpy(out, data);
    } else if (method == 8) {
        var src = std.Io.Reader.fixed(data);
        var window: [flate.max_window_len]u8 = undefined;
        var decoder: flate.Decompress = .init(&src, .raw, &window);
        decoder.reader.readSliceAll(out) catch return 0;
        var extra: [1]u8 = undefined;
        if ((decoder.reader.readSliceShort(&extra) catch return 0) != 0) return 0;
    } else return 0;
    return @intFromBool(std.hash.Crc32.hash(out) == crc);
}
export fn jade_hash(data: [*]const u8, size: usize, digest: *[32]u8) void {
    std.crypto.hash.sha2.Sha256.hash(data[0..size], digest, .{});
}
