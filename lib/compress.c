/* MiniSharp - compression streams (System.IO.Compression): DeflateStream (raw deflate), ZLibStream (zlib: 2-byte
 * header + deflate + Adler-32) and GZipStream (gzip: header + deflate + CRC-32 + length), written in MiniSharp
 * (ms_register_source) over two hidden natives __Zip.Inflate / __Zip.Deflate.
 * Decompressing: on the first read the whole base stream is read and inflated by stb_image's zlib decoder
 * (lib/third_party/stb_image.h, its implementation is in lib/image.c); after that it is a MemoryStream.
 * Compressing: the written bytes are collected and deflated on Close / Dispose by the small encoder below (LZ77 with
 * hash chains + the fixed Huffman codes of RFC 1951; CompressionLevel.NoCompression = stored blocks), then written
 * to the base stream. Not here: a Flush that writes a partial block, gzip files of several members (only the first
 * is read), checking the Adler-32 / CRC-32 of what is read. */
#include "libvalue.h"
#include "lib.h"
#include "third_party/stb_image.h"
#include <string.h>
#include <stdlib.h>

enum { ZF_DEFLATE, ZF_ZLIB, ZF_GZIP };
enum { ZL_OPTIMAL, ZL_FASTEST, ZL_NONE, ZL_SMALLEST };     /* CompressionLevel */

static const char* zip_error = "";
#define MSG_BAD "The archive entry was compressed using an unsupported compression method."
#define MSG_MAGIC "The magic number in GZip header is not correct. Make sure you are passing in a GZip stream."

/* ---------- checksums ---------- */
static uint32_t crc32_of(const uint8_t* p, int n) {
    static uint32_t table[256];
    if (!table[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
    uint32_t c = 0xFFFFFFFFu;
    for (int i = 0; i < n; i++) c = table[(c ^ p[i]) & 255] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
static uint32_t adler32_of(const uint8_t* p, int n) {
    uint32_t a = 1, b = 0;
    while (n > 0) {
        int k = n < 5552 ? n : 5552;            /* the most bytes before b can overflow */
        n -= k;
        while (k--) { a += *p++; b += a; }
        a %= 65521; b %= 65521;
    }
    return b << 16 | a;
}

/* ---------- the deflate encoder ---------- */
typedef struct { uint8_t* p; size_t len, cap; uint32_t bits; int nb, fail; } BitOut;

static void bo_byte(BitOut* o, int b) {
    if (o->len == o->cap) {
        size_t cap = o->cap ? o->cap * 2 : 1024;
        uint8_t* np = (uint8_t*)realloc(o->p, cap);
        if (!np) { o->fail = 1; return; }
        o->p = np; o->cap = cap;
    }
    o->p[o->len++] = (uint8_t)b;
}
static void bo_bits(BitOut* o, uint32_t v, int n) {     /* n <= 16 bits, the lowest first */
    o->bits |= v << o->nb;
    o->nb += n;
    while (o->nb >= 8) { bo_byte(o, (int)(o->bits & 255)); o->bits >>= 8; o->nb -= 8; }
}
static void bo_align(BitOut* o) { if (o->nb > 0) bo_bits(o, 0, 8 - o->nb); }
static void bo_u32be(BitOut* o, uint32_t v) { for (int s = 24; s >= 0; s -= 8) bo_byte(o, (int)(v >> s & 255)); }
static void bo_u32le(BitOut* o, uint32_t v) { for (int s = 0; s < 32; s += 8) bo_byte(o, (int)(v >> s & 255)); }

/* Huffman codes go into the stream from their highest bit */
static void put_code(BitOut* o, uint32_t code, int n) {
    uint32_t r = 0;
    for (int i = 0; i < n; i++) { r = r << 1 | (code & 1); code >>= 1; }
    bo_bits(o, r, n);
}
static void put_lit(BitOut* o, int v) {                 /* the fixed literal/length code */
    if (v < 144) put_code(o, 0x30 + (uint32_t)v, 8);
    else if (v < 256) put_code(o, 0x190 + (uint32_t)(v - 144), 9);
    else if (v < 280) put_code(o, (uint32_t)(v - 256), 7);
    else put_code(o, 0xC0 + (uint32_t)(v - 280), 8);
}
static const uint16_t LBASE[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const uint8_t LEXT[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const uint16_t DBASE[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,
                                   4097,6145,8193,12289,16385,24577};
static const uint8_t DEXT[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
static void put_match(BitOut* o, int len, int dist) {
    int i = 28;
    while (LBASE[i] > len) i--;
    put_lit(o, 257 + i);
    if (LEXT[i]) bo_bits(o, (uint32_t)(len - LBASE[i]), LEXT[i]);
    int j = 29;
    while (DBASE[j] > dist) j--;
    put_code(o, (uint32_t)j, 5);
    if (DEXT[j]) bo_bits(o, (uint32_t)(dist - DBASE[j]), DEXT[j]);
}

#define WSIZE 32768
#define HBITS 15
static int hash3(const uint8_t* p) { return (int)(((uint32_t)p[0] << 16 | p[1] << 8 | p[2]) * 2654435761u >> (32 - HBITS)); }

static void deflate_stored(BitOut* o, const uint8_t* d, int n) {
    int at = 0;
    do {
        int k = n - at > 65535 ? 65535 : n - at;
        bo_bits(o, at + k == n ? 1 : 0, 1);             /* BFINAL */
        bo_bits(o, 0, 2);                               /* BTYPE 00 = stored */
        bo_align(o);
        bo_byte(o, k & 255); bo_byte(o, k >> 8);
        bo_byte(o, ~k & 255); bo_byte(o, (~k >> 8) & 255);
        for (int i = 0; i < k; i++) bo_byte(o, d[at + i]);
        at += k;
    } while (at < n);
}
/* one block with the fixed codes; maxchain = how many earlier places with the same 3 bytes are compared */
static int deflate_fixed(BitOut* o, const uint8_t* d, int n, int maxchain) {
    int* head = (int*)malloc(sizeof(int) << HBITS);
    int* prev = (int*)malloc(sizeof(int) * WSIZE);
    if (!head || !prev) { free(head); free(prev); return 0; }
    for (int i = 0; i < 1 << HBITS; i++) head[i] = -1;
    bo_bits(o, 1, 1);                                   /* BFINAL */
    bo_bits(o, 1, 2);                                   /* BTYPE 01 = fixed codes */
    int i = 0;
    while (i < n) {
        int best = 0, dist = 0;
        if (i + 3 <= n) {
            int maxlen = n - i < 258 ? n - i : 258;
            int c = head[hash3(d + i)], chain = maxchain;
            while (c >= 0 && i - c <= WSIZE && chain-- > 0) {
                if (d[c + best] == d[i + best]) {
                    int l = 0;
                    while (l < maxlen && d[c + l] == d[i + l]) l++;
                    if (l > best) { best = l; dist = i - c; if (l == maxlen) break; }
                }
                int nc = prev[c & (WSIZE - 1)];
                if (nc >= c) break;
                c = nc;
            }
        }
        int step = best >= 3 ? best : 1;
        if (best >= 3) put_match(o, best, dist); else put_lit(o, d[i]);
        for (int k = 0; k < step; k++, i++)
            if (i + 3 <= n) {
                int h = hash3(d + i);
                prev[i & (WSIZE - 1)] = head[h];
                head[h] = i;
            }
    }
    put_lit(o, 256);                                    /* end of block */
    bo_align(o);
    free(head); free(prev);
    return 1;
}

/* d packed in format fmt at the level into o; 0 = out of memory */
static int pack(BitOut* o, const uint8_t* d, int n, int fmt, int level) {
    if (fmt == ZF_ZLIB) {
        bo_byte(o, 0x78);
        bo_byte(o, level == ZL_SMALLEST ? 0xDA : level == ZL_OPTIMAL ? 0x9C : 0x01);
    } else if (fmt == ZF_GZIP) {
        static const uint8_t hdr[8] = {0x1F, 0x8B, 8, 0, 0, 0, 0, 0};   /* deflate, no flags, no time */
        for (int i = 0; i < 8; i++) bo_byte(o, hdr[i]);
        bo_byte(o, level == ZL_SMALLEST ? 2 : level == ZL_FASTEST ? 4 : 0);
        bo_byte(o, 255);                                /* OS: unknown */
    }
    int ok = 1;
    if (level == ZL_NONE) deflate_stored(o, d, n);
    else ok = deflate_fixed(o, d, n, level == ZL_FASTEST ? 8 : level == ZL_SMALLEST ? 1024 : 128);
    if (fmt == ZF_ZLIB) bo_u32be(o, adler32_of(d, n));
    else if (fmt == ZF_GZIP) { bo_u32le(o, crc32_of(d, n)); bo_u32le(o, (uint32_t)n); }
    return ok && !o->fail;
}

static Value n_deflate(VM* vm, Value* a) {
    if (a[0].t != V_OBJ) { ms_vm_fail(vm, "Value cannot be null. (Parameter 'bytes')"); return vnone(); }
    const uint8_t* d = ((ObjBytes*)a[0].as.o)->items;
    int n = ((ObjBytes*)a[0].as.o)->len;
    BitOut o = {0};
    int ok = pack(&o, d, n, a[1].as.i, a[2].as.i);
    Value r = vnone();
    if (ok && !o.fail && o.len <= 0x7FFFFFFF) r = vm_make_bytes(vm, o.p, (int)o.len);
    free(o.p);
    if (r.t == V_NULL) ms_vm_fail(vm, "out of memory");
    return r;
}

/* ---------- inflate (stb_image) ---------- */
/* the start of the deflate data after a gzip header (RFC 1952), -1 = not a gzip header */
static int gzip_skip(const uint8_t* d, int n) {
    if (n < 10 || d[0] != 0x1F || d[1] != 0x8B) { zip_error = MSG_MAGIC; return -1; }
    zip_error = MSG_BAD;
    if (d[2] != 8) return -1;
    int flg = d[3], p = 10;
    if (flg & 4) {                                      /* FEXTRA */
        if (p + 2 > n) return -1;
        p += 2 + (d[p] | d[p + 1] << 8);
    }
    for (int bit = 8; bit <= 16; bit <<= 1)             /* FNAME, FCOMMENT: zero-terminated */
        if (flg & bit) {
            while (p < n && d[p]) p++;
            p++;
        }
    if (flg & 2) p += 2;                                /* FHCRC */
    return p <= n ? p : -1;
}
static Value n_inflate(VM* vm, Value* a) {
    if (a[0].t != V_OBJ) { ms_vm_fail(vm, "Value cannot be null. (Parameter 'bytes')"); return vnone(); }
    const uint8_t* d = ((ObjBytes*)a[0].as.o)->items;
    int n = ((ObjBytes*)a[0].as.o)->len, fmt = a[1].as.i;
    if (n == 0) return vm_make_bytes(vm, NULL, 0);      /* an empty stream reads as nothing, as in .NET */
    zip_error = MSG_BAD;
    int start = 0, hdr = 0;
    if (fmt == ZF_GZIP) {
        if ((start = gzip_skip(d, n)) < 0) return vnone();
    } else if (fmt == ZF_ZLIB) {
        if (n < 2 || (d[0] & 15) != 8 || (d[0] >> 4) > 7 || (d[0] << 8 | d[1]) % 31 || (d[1] & 32)) return vnone();
        hdr = 1;
    }
    int outlen = 0;
    char* out = stbi_zlib_decode_malloc_guesssize_headerflag((const char*)d + start, n - start,
                                                            n * 4 > 16384 ? n * 4 : 16384, &outlen, hdr);
    if (!out) return vnone();
    Value r = vm_make_bytes(vm, out, outlen);
    free(out);
    if (r.t == V_NULL) ms_vm_fail(vm, "out of memory");
    return r;
}
/* ---------- PNG (RGBA, 8 bits) ---------- */
static int paeth(int a, int b, int c) {
    int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}
static void png_chunk(BitOut* o, const char* type, const uint8_t* data, int n) {
    bo_u32be(o, (uint32_t)n);
    size_t from = o->len;
    for (int i = 0; i < 4; i++) bo_byte(o, type[i]);
    for (int i = 0; i < n; i++) bo_byte(o, data[i]);
    if (!o->fail) bo_u32be(o, crc32_of(o->p + from, (int)(o->len - from)));
}
/* the PNG file (RGBA, 8 bits) of w x h pixels into a malloc'd buffer (*out, *len; free it); 0 = out of memory */
int lib_png_encode(const unsigned char* px, int w, int h, unsigned char** out, size_t* len) {
    int stride = w * 4;
    *out = NULL; *len = 0;
    uint8_t* rows = (uint8_t*)malloc((size_t)(stride + 1) * (size_t)h);
    if (!rows) return 0;
    /* each row: the filter (0 none, 1 sub, 2 up, 3 average, 4 paeth) with the smallest sum of |byte| */
    for (int y = 0; y < h; y++) {
        const uint8_t* cur = px + (size_t)y * stride;
        const uint8_t* up = y ? cur - stride : NULL;
        uint8_t* outr = rows + (size_t)y * (stride + 1);
        long best = -1;
        for (int f = 0; f < 5; f++) {
            uint8_t* t = outr + 1;
            long sum = 0;
            for (int x = 0; x < stride; x++) {
                int l = x >= 4 ? cur[x - 4] : 0, u = up ? up[x] : 0, ul = up && x >= 4 ? up[x - 4] : 0;
                int pred = f == 0 ? 0 : f == 1 ? l : f == 2 ? u : f == 3 ? (l + u) / 2 : paeth(l, u, ul);
                int v = (cur[x] - pred) & 255;
                sum += v < 128 ? v : 256 - v;
            }
            if (best < 0 || sum < best) {
                best = sum;
                outr[0] = (uint8_t)f;
                for (int x = 0; x < stride; x++) {
                    int l = x >= 4 ? cur[x - 4] : 0, u = up ? up[x] : 0, ul = up && x >= 4 ? up[x - 4] : 0;
                    int pred = f == 0 ? 0 : f == 1 ? l : f == 2 ? u : f == 3 ? (l + u) / 2 : paeth(l, u, ul);
                    t[x] = (uint8_t)(cur[x] - pred);
                }
            }
        }
    }
    BitOut z = {0}, o = {0};
    int ok = pack(&z, rows, (stride + 1) * h, ZF_ZLIB, ZL_OPTIMAL);
    free(rows);
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    for (int i = 0; i < 8; i++) bo_byte(&o, sig[i]);
    uint8_t ihdr[13] = {(uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w,
                        (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h,
                        8, 6, 0, 0, 0};                 /* 8 bits, RGBA, deflate, no interlace */
    png_chunk(&o, "IHDR", ihdr, 13);
    if (ok) png_chunk(&o, "IDAT", z.p, (int)z.len);
    png_chunk(&o, "IEND", NULL, 0);
    free(z.p);
    if (!ok || o.fail) { free(o.p); return 0; }
    *out = o.p; *len = o.len;
    return 1;
}
/* the PNG file with a palette (8-bit indexes idx, w x h; pal = n colors RGBA, n <= 256) into *out (free it); 0 = out of memory.
   Rows without a filter (the usual choice for palette pictures); tRNS only up to the last color that is not opaque. */
int lib_png_encode_indexed(const unsigned char* idx, int w, int h, const unsigned char* pal, int n,
                           unsigned char** out, size_t* len) {
    *out = NULL; *len = 0;
    uint8_t* rows = (uint8_t*)malloc((size_t)(w + 1) * (size_t)h);
    if (!rows) return 0;
    for (int y = 0; y < h; y++) {
        rows[(size_t)y * (w + 1)] = 0;
        memcpy(rows + (size_t)y * (w + 1) + 1, idx + (size_t)y * w, (size_t)w);
    }
    BitOut z = {0}, o = {0};
    int ok = pack(&z, rows, (w + 1) * h, ZF_ZLIB, ZL_OPTIMAL);
    free(rows);
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    for (int i = 0; i < 8; i++) bo_byte(&o, sig[i]);
    uint8_t ihdr[13] = {(uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w,
                        (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h,
                        8, 3, 0, 0, 0};                 /* 8 bits, palette, deflate, no interlace */
    png_chunk(&o, "IHDR", ihdr, 13);
    uint8_t plte[768], trns[256];
    int nt = 0;
    for (int i = 0; i < n; i++) {
        plte[i * 3] = pal[i * 4]; plte[i * 3 + 1] = pal[i * 4 + 1]; plte[i * 3 + 2] = pal[i * 4 + 2];
        trns[i] = pal[i * 4 + 3];
        if (trns[i] != 255) nt = i + 1;
    }
    png_chunk(&o, "PLTE", plte, n * 3);
    if (nt) png_chunk(&o, "tRNS", trns, nt);
    if (ok) png_chunk(&o, "IDAT", z.p, (int)z.len);
    png_chunk(&o, "IEND", NULL, 0);
    free(z.p);
    if (!ok || o.fail) { free(o.p); return 0; }
    *out = o.p; *len = o.len;
    return 1;
}
/* __Zip.Png(rgba, w, h): the PNG file; Png.Encode checks the arguments before */
static Value n_png(VM* vm, Value* a) {
    const uint8_t* px = ((ObjBytes*)a[0].as.o)->items;
    unsigned char* out; size_t len;
    if (!lib_png_encode(px, a[1].as.i, a[2].as.i, &out, &len)) { ms_vm_fail(vm, "out of memory"); return vnone(); }
    Value r = vm_make_bytes(vm, out, (int)len);
    free(out);
    if (r.t == V_NULL) ms_vm_fail(vm, "out of memory");
    return r;
}

static Value n_ziperror(VM* vm, Value* a) {
    (void)a;
    Value r = vm_make_string(vm, zip_error, (int)strlen(zip_error));
    if (r.t == V_NULL) ms_vm_fail(vm, "out of memory");
    return r;
}

static const NativeDef compress_natives[] = {
    {"__Zip", "Inflate", 2, {BA, I}, BA, n_inflate},
    {"__Zip", "Deflate", 3, {BA, I, I}, BA, n_deflate},
    {"__Zip", "Error", 0, {0}, S, n_ziperror},
    {"__Zip", "Png", 3, {BA, I, I}, BA, n_png},
};

/* ---------- the classes ---------- */
static const char COMPRESS_SRC[] =
"enum CompressionMode { Decompress, Compress }\n"
"enum CompressionLevel { Optimal, Fastest, NoCompression, SmallestSize }\n"
"class InvalidDataException : SystemException\n"
"{\n"
"    public InvalidDataException() : base(\"Found invalid data while decoding.\") { }\n"
"    public InvalidDataException(string message) : base(message) { }\n"
"    public InvalidDataException(string message, Exception innerException) : base(message, innerException) { }\n"
"}\n"
/* __fmt: 0 deflate, 1 zlib, 2 gzip (as in compress.c) */
"abstract class __ZipStream : Stream\n"
"{\n"
"    Stream __s;\n"
"    int __fmt, __level;\n"
"    bool __decomp, __leave, __closed;\n"
"    MemoryStream __m;\n"
"    protected void __Init(Stream stream, int fmt, bool decompress, int level, bool leaveOpen)\n"
"    {\n"
"        if (stream == null) throw new ArgumentNullException(\"stream\");\n"
"        if (decompress && !stream.CanRead) throw new ArgumentException(\"Stream does not support reading.\", \"stream\");\n"
"        if (!decompress && !stream.CanWrite) throw new ArgumentException(\"Stream does not support writing.\", \"stream\");\n"
"        __s = stream; __fmt = fmt; __decomp = decompress; __level = level; __leave = leaveOpen;\n"
"        if (!decompress) __m = new MemoryStream();\n"
"    }\n"
"    protected static int __Mode(CompressionMode mode)\n"
"    {\n"
"        if (mode != CompressionMode.Decompress && mode != CompressionMode.Compress)\n"
"            throw new ArgumentOutOfRangeException(\"mode\");\n"
"        return mode == CompressionMode.Decompress ? 1 : 0;\n"
"    }\n"
"    protected static int __Level(CompressionLevel level)\n"
"    {\n"
"        if (level < CompressionLevel.Optimal || level > CompressionLevel.SmallestSize)\n"
"            throw new ArgumentOutOfRangeException(\"compressionLevel\");\n"
"        return (int)level;\n"
"    }\n"
"    public Stream BaseStream => __s;\n"
"    public override bool CanRead => !__closed && __decomp;\n"
"    public override bool CanWrite => !__closed && !__decomp;\n"
"    public override bool CanSeek => false;\n"
"    public override int Length => throw new NotSupportedException(\"This operation is not supported.\");\n"
"    public override int Position\n"
"    {\n"
"        get { throw new NotSupportedException(\"This operation is not supported.\"); }\n"
"        set { throw new NotSupportedException(\"This operation is not supported.\"); }\n"
"    }\n"
"    public override int Seek(int offset, SeekOrigin origin) { throw new NotSupportedException(\"This operation is not supported.\"); }\n"
"    public override void SetLength(int value) { throw new NotSupportedException(\"This operation is not supported.\"); }\n"
"    void __Open() { if (__closed) throw new ObjectDisposedException(null, \"Cannot access a closed Stream.\"); }\n"
"    MemoryStream __Data()\n"
"    {\n"
"        __Open();\n"
"        if (!__decomp) throw new NotSupportedException(\"Reading from the compression stream is not supported.\");\n"
"        if (__m == null)\n"
"        {\n"
"            MemoryStream all = new MemoryStream();\n"
"            __s.CopyTo(all);\n"
"            byte[] plain = __Zip.Inflate(all.ToArray(), __fmt);\n"
"            if (plain == null) throw new InvalidDataException(__Zip.Error());\n"
"            __m = new MemoryStream(plain);\n"
"        }\n"
"        return __m;\n"
"    }\n"
"    public override __BufferStream __Buffer() => __decomp && !__closed ? __Data() : null;\n"
"    public override int Read(byte[] buffer, int offset, int count)\n"
"    {\n"
"        __CheckArgs(buffer, offset, count);\n"
"        return __Data().Read(buffer, offset, count);\n"
"    }\n"
"    public override int ReadByte() => __Data().ReadByte();\n"
"    public override void Write(byte[] buffer, int offset, int count)\n"
"    {\n"
"        __CheckArgs(buffer, offset, count);\n"
"        __Open();\n"
"        if (__decomp) throw new NotSupportedException(\"Writing to the compression stream is not supported.\");\n"
"        __m.Write(buffer, offset, count);\n"
"    }\n"
"    public override void WriteByte(byte value)\n"
"    {\n"
"        __Open();\n"
"        if (__decomp) throw new NotSupportedException(\"Writing to the compression stream is not supported.\");\n"
"        __m.WriteByte(value);\n"
"    }\n"
"    public override void Flush() { __Open(); }\n"
"    public override void Close()\n"
"    {\n"
"        if (__closed) return;\n"
"        __closed = true;\n"
"        if (!__decomp)\n"
"        {\n"
"            byte[] packed = __Zip.Deflate(__m.ToArray(), __fmt, __level);\n"
"            __s.Write(packed, 0, packed.Length);\n"
"        }\n"
"        if (__m != null) __m.Close();\n"
"        if (!__leave) __s.Close();\n"
"    }\n"
"}\n"
#define ZIP_CLASS(cls, fmt) \
"class " cls " : __ZipStream\n" \
"{\n" \
"    public " cls "(Stream stream, CompressionMode mode) { __Init(stream, " fmt ", __Mode(mode) == 1, 0, false); }\n" \
"    public " cls "(Stream stream, CompressionMode mode, bool leaveOpen) { __Init(stream, " fmt ", __Mode(mode) == 1, 0, leaveOpen); }\n" \
"    public " cls "(Stream stream, CompressionLevel compressionLevel) { __Init(stream, " fmt ", false, __Level(compressionLevel), false); }\n" \
"    public " cls "(Stream stream, CompressionLevel compressionLevel, bool leaveOpen) { __Init(stream, " fmt ", false, __Level(compressionLevel), leaveOpen); }\n" \
"}\n"
ZIP_CLASS("DeflateStream", "0")
ZIP_CLASS("ZLibStream", "1")
ZIP_CLASS("GZipStream", "2")
/* a picture as a PNG file: rgba = w * h * 4 bytes (R, G, B, A), row after row from the top */
"static class Png\n"
"{\n"
"    public static byte[] Encode(byte[] rgba, int width, int height)\n"
"    {\n"
"        if (rgba == null) throw new ArgumentNullException(\"rgba\");\n"
"        if (width <= 0 || height <= 0 || width > 16384 || height > 16384)\n"
"            throw new ArgumentOutOfRangeException(\"width\", \"Width and height must be 1..16384.\");\n"
"        if (rgba.Length != width * height * 4)\n"
"            throw new ArgumentException(\"rgba must have width * height * 4 = \" + (width * height * 4) + \" bytes, it has \" + rgba.Length + \".\", \"rgba\");\n"
"        return __Zip.Png(rgba, width, height);\n"
"    }\n"
"    public static void Save(string path, byte[] rgba, int width, int height) { File.WriteAllBytes(path, Encode(rgba, width, height)); }\n"
"}\n";

void lib_register_compress(void) {
    MS_REGISTER(compress_natives);
    ms_register_source(COMPRESS_SRC);
}
