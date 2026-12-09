/* MiniSharp - streams (System.IO): Stream, MemoryStream, FileStream, BinaryReader / BinaryWriter, StreamReader /
 * StreamWriter, and Encoding (System.Text), written in MiniSharp (ms_register_source) over byte[] and a few natives:
 * Array.Copy and the hidden __Bits (float bits, UTF-8). A FileStream holds the whole file in memory (files on the
 * console are small; up to MS_MAX_BYTES: 256 MB there, 1 GB on the PC): opening reads it, Flush / Close / Dispose writes it back when it was changed.
 * Not here: async methods, long (Position and Length are int), ReadInt64 / ReadDouble's full precision (double is
 * float in MiniSharp, so BinaryWriter.Write(double) writes 4 bytes). */
#include "libvalue.h"
#include "lib.h"
#include <string.h>
#include <stdlib.h>

/* ---------- natives ---------- */
static int arr_len(Value v) { return v.as.o->type == O_BYTES ? ((ObjBytes*)v.as.o)->len : ((ObjArray*)v.as.o)->len; }

static Value n_arraycopy5(VM* vm, Value* a) {
    if (a[0].t != V_OBJ) { ms_vm_fail(vm, "Value cannot be null. (Parameter 'sourceArray')"); return vnone(); }
    if (a[2].t != V_OBJ) { ms_vm_fail(vm, "Value cannot be null. (Parameter 'destinationArray')"); return vnone(); }
    Obj* s = a[0].as.o; Obj* d = a[2].as.o;
    if ((s->type != O_ARRAY && s->type != O_BYTES) || (d->type != O_ARRAY && d->type != O_BYTES)) {
        ms_vm_fail(vm, "Array.Copy: both must be arrays"); return vnone();
    }
    if (s->type != d->type) { ms_vm_fail(vm, "Array.Copy: arrays of different types"); return vnone(); }
    int si = a[1].as.i, di = a[3].as.i, n = a[4].as.i;
    if (si < 0 || di < 0 || n < 0) { ms_vm_fail(vm, "Array.Copy: index and length must not be negative"); return vnone(); }
    if (si > arr_len(a[0]) - n || di > arr_len(a[2]) - n) {
        ms_vm_fail(vm, "Array.Copy: %d items from %d do not fit (lengths %d and %d)", n, si, arr_len(a[0]), arr_len(a[2]));
        return vnone();
    }
    if (s->type == O_BYTES) memmove(((ObjBytes*)d)->items + di, ((ObjBytes*)s)->items + si, (size_t)n);
    else memmove(((ObjArray*)d)->items + di, ((ObjArray*)s)->items + si, sizeof(Value) * (size_t)n);
    return vnone();
}
static Value n_arraycopy3(VM* vm, Value* a) {
    Value b[5] = { a[0], vint(0), a[1], vint(0), a[2] };
    return n_arraycopy5(vm, b);
}

static Value n_float(VM* vm, Value* a) { (void)vm; float f; memcpy(&f, &a[0].as.i, 4); return vfloat(f); }
static Value n_floatbits(VM* vm, Value* a) { (void)vm; int32_t i; memcpy(&i, &a[0].as.f, 4); return vint(i); }
static Value n_double(VM* vm, Value* a) {           /* 8 bytes of a double (low, high) -> the nearest float */
    (void)vm;
    uint64_t u = (uint64_t)(uint32_t)a[0].as.i | (uint64_t)(uint32_t)a[1].as.i << 32;
    double d; memcpy(&d, &u, 8);
    return vfloat((float)d);
}
static Value n_doublebits(VM* vm, Value* a) {      /* a float as a double: the low (0) or high (1) 4 bytes */
    (void)vm;
    double d = a[0].as.f; uint64_t u; memcpy(&u, &d, 8);
    return vint((int32_t)(uint32_t)(a[1].as.i ? u >> 32 : u));
}

static int range_ok(VM* vm, Value b, int i, int n) {
    if (b.t != V_OBJ) { ms_vm_fail(vm, "Value cannot be null. (Parameter 'bytes')"); return 0; }
    int len = ((ObjBytes*)b.as.o)->len;
    if (i < 0 || n < 0 || i > len - n) { ms_vm_fail(vm, "Encoding: %d bytes from %d are outside the array (length %d)", n, i, len); return 0; }
    return 1;
}
/* UTF-8 bytes -> string: MiniSharp strings are UTF-8, so the bytes are taken as they are */
static Value n_utf8(VM* vm, Value* a) {
    if (!range_ok(vm, a[0], a[1].as.i, a[2].as.i)) return vnone();
    Value r = vm_make_string(vm, (const char*)((ObjBytes*)a[0].as.o)->items + a[1].as.i, a[2].as.i);
    if (r.t == V_NULL) ms_vm_fail(vm, "out of memory");
    return r;
}
static Value n_ascii(VM* vm, Value* a) {            /* bytes above 127 become '?' */
    if (!range_ok(vm, a[0], a[1].as.i, a[2].as.i)) return vnone();
    int n = a[2].as.i;
    const uint8_t* src = ((ObjBytes*)a[0].as.o)->items + a[1].as.i;
    char* tmp = (char*)malloc((size_t)n + 1);
    if (!tmp) { ms_vm_fail(vm, "out of memory"); return vnone(); }
    for (int i = 0; i < n; i++) tmp[i] = src[i] < 128 ? (char)src[i] : '?';
    Value r = vm_make_string(vm, tmp, n);
    free(tmp);
    if (r.t == V_NULL) ms_vm_fail(vm, "out of memory");
    return r;
}
static Value n_utf8bytes(VM* vm, Value* a) {
    if (a[0].t != V_OBJ) { ms_vm_fail(vm, "Value cannot be null. (Parameter 's')"); return vnone(); }
    ObjString* s = (ObjString*)a[0].as.o;
    Value r = vm_make_bytes(vm, s->chars, s->len);
    if (r.t == V_NULL) ms_vm_fail(vm, "out of memory");
    return r;
}
static Value n_asciibytes(VM* vm, Value* a) {      /* characters above 127 become '?' */
    if (a[0].t != V_OBJ) { ms_vm_fail(vm, "Value cannot be null. (Parameter 's')"); return vnone(); }
    ObjString* s = (ObjString*)a[0].as.o;
    int n = ms_str_length(s);
    Value r = vm_make_bytes(vm, NULL, n);
    if (r.t == V_NULL) { ms_vm_fail(vm, "out of memory"); return r; }
    uint8_t* dst = ((ObjBytes*)r.as.o)->items;
    for (int i = 0, o = 0; i < n; i++) {
        int adv, cp = ms_utf8_decode(s->chars + o, s->len - o, &adv);
        dst[i] = cp < 128 ? (uint8_t)cp : '?';
        o += adv;
    }
    return r;
}

static const NativeDef stream_natives[] = {
    {"Array", "Copy", 5, {T_OBJECT, I, T_OBJECT, I, I}, VD, n_arraycopy5},
    {"Array", "Copy", 3, {T_OBJECT, T_OBJECT, I}, VD, n_arraycopy3},
    {"__Bits", "Float", 1, {I}, F, n_float},
    {"__Bits", "FloatBits", 1, {F}, I, n_floatbits},
    {"__Bits", "Double", 2, {I, I}, F, n_double},
    {"__Bits", "DoubleBits", 2, {F, I}, I, n_doublebits},
    {"__Bits", "Utf8", 3, {BA, I, I}, S, n_utf8},
    {"__Bits", "Ascii", 3, {BA, I, I}, S, n_ascii},
    {"__Bits", "Utf8Bytes", 1, {S}, BA, n_utf8bytes},
    {"__Bits", "AsciiBytes", 1, {S}, BA, n_asciibytes},
};

/* ---------- the classes ---------- */
static const char STREAM_SRC[] =
"enum SeekOrigin { Begin, Current, End }\n"
"enum FileMode { CreateNew = 1, Create, Open, OpenOrCreate, Truncate, Append }\n"
"enum FileAccess { Read = 1, Write, ReadWrite }\n"
"class ObjectDisposedException : InvalidOperationException\n"
"{\n"
"    public ObjectDisposedException() : base(\"Cannot access a disposed object.\") { }\n"
"    public ObjectDisposedException(string objectName) : base(\"Cannot access a disposed object. Object name: '\" + objectName + \"'.\") { }\n"
"    public ObjectDisposedException(string objectName, string message) : base(message) { }\n"
"}\n"
"interface IDisposable { void Dispose(); }\n"
"abstract class Stream : IDisposable\n"
"{\n"
"    public virtual bool CanRead => true;\n"
"    public virtual bool CanWrite => true;\n"
"    public virtual bool CanSeek => true;\n"
"    public abstract int Length { get; }\n"
"    public abstract int Position { get; set; }\n"
"    public abstract int Read(byte[] buffer, int offset, int count);\n"
"    public abstract void Write(byte[] buffer, int offset, int count);\n"
"    public abstract int Seek(int offset, SeekOrigin origin);\n"
"    public abstract void SetLength(int value);\n"
"    public virtual void Flush() { }\n"
"    public virtual int ReadByte()\n"
"    {\n"
"        byte[] one = new byte[1];\n"
"        return Read(one, 0, 1) == 0 ? -1 : one[0];\n"
"    }\n"
"    public virtual void WriteByte(byte value)\n"
"    {\n"
"        byte[] one = { value };\n"
"        Write(one, 0, 1);\n"
"    }\n"
"    public void CopyTo(Stream destination)\n"
"    {\n"
"        if (destination == null) throw new ArgumentNullException(\"destination\");\n"
"        byte[] buf = new byte[81920];\n"
"        int n;\n"
"        while ((n = Read(buf, 0, buf.Length)) > 0) destination.Write(buf, 0, n);\n"
"    }\n"
"    public virtual void Close() { }\n"
"    public void Dispose() { Close(); }\n"
/* the bytes in memory behind the stream, for BinaryReader's fast path (null = read through Read / ReadByte) */
"    public virtual __BufferStream __Buffer() => this as __BufferStream;\n"
"    protected static void __CheckArgs(byte[] buffer, int offset, int count)\n"
"    {\n"
"        if (buffer == null) throw new ArgumentNullException(\"buffer\");\n"
"        if (offset < 0) throw new ArgumentOutOfRangeException(\"offset\", \"Non-negative number required.\");\n"
"        if (count < 0) throw new ArgumentOutOfRangeException(\"count\", \"Non-negative number required.\");\n"
"        if (buffer.Length - offset < count)\n"
"            throw new ArgumentException(\"Offset and length were out of bounds for the array or count is greater than the number of elements from index to the end of the source collection.\");\n"
"    }\n"
"}\n"
/* the bytes in memory: MemoryStream and FileStream; BinaryReader reads __buf directly */
"class __BufferStream : Stream\n"
"{\n"
"    public byte[] __buf = new byte[0];\n"
"    public int __len, __pos;\n"
"    public bool __closed, __fixed;\n"
"    protected void __Open() { if (__closed) throw new ObjectDisposedException(null, \"Cannot access a closed Stream.\"); }\n"
"    public override bool CanRead => !__closed;\n"
"    public override bool CanWrite => !__closed;\n"
"    public override bool CanSeek => !__closed;\n"
"    public override int Length { get { __Open(); return __len; } }\n"
"    public override int Position\n"
"    {\n"
"        get { __Open(); return __pos; }\n"
"        set\n"
"        {\n"
"            __Open();\n"
"            if (value < 0) throw new ArgumentOutOfRangeException(\"value\", \"Non-negative number required.\");\n"
"            __pos = value;\n"
"        }\n"
"    }\n"
"    public override int Read(byte[] buffer, int offset, int count)\n"
"    {\n"
"        __CheckArgs(buffer, offset, count);\n"
"        __Open();\n"
"        int n = __len - __pos;\n"
"        if (n > count) n = count;\n"
"        if (n <= 0) return 0;\n"
"        Array.Copy(__buf, __pos, buffer, offset, n);\n"
"        __pos += n;\n"
"        return n;\n"
"    }\n"
"    public override int ReadByte()\n"
"    {\n"
"        __Open();\n"
"        if (__pos >= __len) return -1;\n"
"        return __buf[__pos++];\n"
"    }\n"
"    void __Room(int size)\n"
"    {\n"
"        if (size <= __buf.Length) return;\n"
"        if (__fixed) throw new NotSupportedException(\"Memory stream is not expandable.\");\n"
"        int cap = __buf.Length * 2;\n"
"        if (cap < 256) cap = 256;\n"
"        if (cap < size) cap = size;\n"
"        byte[] nb = new byte[cap];\n"
"        Array.Copy(__buf, nb, __len);\n"
"        __buf = nb;\n"
"    }\n"
"    public override void Write(byte[] buffer, int offset, int count)\n"
"    {\n"
"        __CheckArgs(buffer, offset, count);\n"
"        __Open();\n"
"        if (!CanWrite) throw new NotSupportedException(\"Stream does not support writing.\");\n"
"        int end = __pos + count;\n"
"        __Room(end);\n"
"        if (__pos > __len) Array.Copy(new byte[__pos - __len], 0, __buf, __len, __pos - __len);\n"
"        Array.Copy(buffer, offset, __buf, __pos, count);\n"
"        __pos = end;\n"
"        if (end > __len) __len = end;\n"
"        __Changed();\n"
"    }\n"
"    public override void WriteByte(byte value)\n"
"    {\n"
"        __Open();\n"
"        if (!CanWrite) throw new NotSupportedException(\"Stream does not support writing.\");\n"
"        __Room(__pos + 1);\n"
"        if (__pos > __len) Array.Copy(new byte[__pos - __len], 0, __buf, __len, __pos - __len);\n"
"        __buf[__pos++] = value;\n"
"        if (__pos > __len) __len = __pos;\n"
"        __Changed();\n"
"    }\n"
"    protected virtual void __Changed() { }\n"
"    public override int Seek(int offset, SeekOrigin origin)\n"
"    {\n"
"        __Open();\n"
"        int p = origin == SeekOrigin.Begin ? offset : origin == SeekOrigin.Current ? __pos + offset : __len + offset;\n"
"        if (p < 0) throw new IOException(\"An attempt was made to move the position before the beginning of the stream.\");\n"
"        __pos = p;\n"
"        return p;\n"
"    }\n"
"    public override void SetLength(int value)\n"
"    {\n"
"        __Open();\n"
"        if (value < 0) throw new ArgumentOutOfRangeException(\"value\", \"Non-negative number required.\");\n"
"        __Room(value);\n"
"        if (value > __len) Array.Copy(new byte[value - __len], 0, __buf, __len, value - __len);\n"
"        __len = value;\n"
"        if (__pos > value) __pos = value;\n"
"        __Changed();\n"
"    }\n"
"    public byte[] ToArray()\n"
"    {\n"
"        byte[] r = new byte[__len];\n"
"        Array.Copy(__buf, r, __len);\n"
"        return r;\n"
"    }\n"
"    public override void Close() { __closed = true; }\n"
"}\n"
"class MemoryStream : __BufferStream\n"
"{\n"
"    public MemoryStream() { }\n"
"    public MemoryStream(int capacity)\n"
"    {\n"
"        if (capacity < 0) throw new ArgumentOutOfRangeException(\"capacity\", \"Non-negative number required.\");\n"
"        __buf = new byte[capacity];\n"
"    }\n"
"    public MemoryStream(byte[] buffer)\n"
"    {\n"
"        if (buffer == null) throw new ArgumentNullException(\"buffer\");\n"
"        __buf = buffer; __len = buffer.Length; __fixed = true;\n"
"    }\n"
"    public int Capacity => __buf.Length;\n"
"    public byte[] GetBuffer() => __buf;\n"
"}\n"
"class FileStream : __BufferStream\n"
"{\n"
"    string __path;\n"
"    FileAccess __access;\n"
"    bool __dirty;\n"
"    public FileStream(string path, FileMode mode) : this(path, mode, mode == FileMode.Append ? FileAccess.Write : FileAccess.ReadWrite) { }\n"
"    public FileStream(string path, FileMode mode, FileAccess access)\n"
"    {\n"
"        if (path == null) throw new ArgumentNullException(\"path\");\n"
"        __path = path; __access = access;\n"
"        bool exists = File.Exists(path);\n"
"        if (mode == FileMode.CreateNew && exists) throw new IOException(\"The file '\" + path + \"' already exists.\");\n"
"        if ((mode == FileMode.Open || mode == FileMode.Truncate) && !exists) File.ReadAllBytes(path);\n"
"        if (exists && (mode == FileMode.Open || mode == FileMode.OpenOrCreate || mode == FileMode.Append))\n"
"        {\n"
"            __buf = File.ReadAllBytes(path);\n"
"            __len = __buf.Length;\n"
"        }\n"
"        else if (access != FileAccess.Read) File.WriteAllBytes(path, __buf);\n"
"        if (mode == FileMode.Append) __pos = __len;\n"
"    }\n"
"    public string Name => __path;\n"
"    public override bool CanRead => !__closed && __access != FileAccess.Write;\n"
"    public override bool CanWrite => !__closed && __access != FileAccess.Read;\n"
"    public override int Read(byte[] buffer, int offset, int count)\n"
"    {\n"
"        if (__access == FileAccess.Write) throw new NotSupportedException(\"Stream does not support reading.\");\n"
"        return base.Read(buffer, offset, count);\n"
"    }\n"
"    protected override void __Changed() { __dirty = true; }\n"
"    public override void Flush()\n"
"    {\n"
"        __Open();\n"
"        if (!__dirty) return;\n"
"        File.WriteAllBytes(__path, ToArray());\n"
"        __dirty = false;\n"
"    }\n"
"    public override void Close()\n"
"    {\n"
"        if (__closed) return;\n"
"        Flush();\n"
"        base.Close();\n"
"    }\n"
"}\n"
"class BinaryReader : IDisposable\n"
"{\n"
"    Stream __s;\n"
"    __BufferStream __b;\n"
"    public BinaryReader(Stream input)\n"
"    {\n"
"        if (input == null) throw new ArgumentNullException(\"input\");\n"
"        __s = input;\n"
"        __b = input.__Buffer();\n"
"    }\n"
"    public Stream BaseStream => __s;\n"
"    int __Byte()\n"
"    {\n"
"        if (__b != null && !__b.__closed)\n"
"        {\n"
"            if (__b.__pos >= __b.__len) throw new EndOfStreamException();\n"
"            return __b.__buf[__b.__pos++];\n"
"        }\n"
"        int v = __s.ReadByte();\n"
"        if (v < 0) throw new EndOfStreamException();\n"
"        return v;\n"
"    }\n"
"    public byte ReadByte() => (byte)__Byte();\n"
"    public sbyte ReadSByte() => (sbyte)__Byte();\n"
"    public bool ReadBoolean() => __Byte() != 0;\n"
"    public short ReadInt16() { int a = __Byte(); return (short)(a | __Byte() << 8); }\n"
"    public ushort ReadUInt16() { int a = __Byte(); return (ushort)(a | __Byte() << 8); }\n"
"    public int ReadInt32()\n"
"    {\n"
"        if (__b != null && !__b.__closed && __b.__pos + 4 <= __b.__len)\n"
"        {\n"
"            byte[] d = __b.__buf;\n"
"            int p = __b.__pos;\n"
"            __b.__pos = p + 4;\n"
"            return d[p] | d[p + 1] << 8 | d[p + 2] << 16 | d[p + 3] << 24;\n"
"        }\n"
"        int a = __Byte(), b = __Byte(), c = __Byte();\n"
"        return a | b << 8 | c << 16 | __Byte() << 24;\n"
"    }\n"
"    public int ReadUInt32() => ReadInt32();\n"
"    public float ReadSingle() => __Bits.Float(ReadInt32());\n"
"    public float ReadDouble() { int lo = ReadInt32(); return __Bits.Double(lo, ReadInt32()); }\n"
"    public byte[] ReadBytes(int count)\n"
"    {\n"
"        if (count < 0) throw new ArgumentOutOfRangeException(\"count\", \"Non-negative number required.\");\n"
"        byte[] r = new byte[count];\n"
"        int got = 0;\n"
"        while (got < count)\n"
"        {\n"
"            int n = __s.Read(r, got, count - got);\n"
"            if (n == 0) break;\n"
"            got += n;\n"
"        }\n"
"        if (got == count) return r;\n"
"        byte[] part = new byte[got];\n"
"        Array.Copy(r, part, got);\n"
"        return part;\n"
"    }\n"
"    public int Read(byte[] buffer, int index, int count) => __s.Read(buffer, index, count);\n"
"    public char ReadChar()\n"
"    {\n"
"        int b = __Byte();\n"
"        if (b < 0x80) return (char)b;\n"
"        int n = b >= 0xF0 ? 3 : b >= 0xE0 ? 2 : 1;\n"
"        int cp = b & (0x3F >> n);\n"
"        for (int i = 0; i < n; i++) cp = cp << 6 | (__Byte() & 0x3F);\n"
"        return (char)cp;\n"
"    }\n"
"    public char[] ReadChars(int count)\n"
"    {\n"
"        char[] r = new char[count];\n"
"        for (int i = 0; i < count; i++) r[i] = ReadChar();\n"
"        return r;\n"
"    }\n"
"    public int PeekChar()\n"
"    {\n"
"        if (!__s.CanSeek) return -1;\n"
"        int p = __s.Position;\n"
"        int b = __s.ReadByte();\n"
"        __s.Position = p;\n"
"        return b;\n"
"    }\n"
"    public int Read7BitEncodedInt()\n"
"    {\n"
"        int r = 0, shift = 0, b;\n"
"        do\n"
"        {\n"
"            if (shift == 35) throw new FormatException(\"Too many bytes in what should have been a 7-bit encoded integer.\");\n"
"            b = __Byte();\n"
"            r |= (b & 0x7F) << shift;\n"
"            shift += 7;\n"
"        } while ((b & 0x80) != 0);\n"
"        return r;\n"
"    }\n"
"    public string ReadString()\n"
"    {\n"
"        int n = Read7BitEncodedInt();\n"
"        if (n < 0) throw new IOException(\"Invalid string length.\");\n"
"        byte[] d = ReadBytes(n);\n"
"        if (d.Length < n) throw new EndOfStreamException();\n"
"        return __Bits.Utf8(d, 0, n);\n"
"    }\n"
"    public void Close() { __s.Close(); }\n"
"    public void Dispose() { Close(); }\n"
"}\n"
"class BinaryWriter : IDisposable\n"
"{\n"
"    Stream __s;\n"
"    byte[] __t = new byte[8];\n"
"    public BinaryWriter(Stream output)\n"
"    {\n"
"        if (output == null) throw new ArgumentNullException(\"output\");\n"
"        __s = output;\n"
"    }\n"
"    public Stream BaseStream => __s;\n"
"    void __Put(int v, int n)\n"
"    {\n"
"        for (int i = 0; i < n; i++) { __t[i] = (byte)v; v >>= 8; }\n"
"        __s.Write(__t, 0, n);\n"
"    }\n"
"    public void Write(byte value) { __s.WriteByte(value); }\n"
"    public void Write(sbyte value) { __s.WriteByte((byte)value); }\n"
"    public void Write(bool value) { __s.WriteByte(value ? (byte)1 : (byte)0); }\n"
"    public void Write(short value) { __Put(value, 2); }\n"
"    public void Write(ushort value) { __Put(value, 2); }\n"
"    public void Write(int value) { __Put(value, 4); }\n"
"    public void Write(float value) { __Put(__Bits.FloatBits(value), 4); }\n"
"    public void Write(char ch)\n"
"    {\n"
"        byte[] d = __Bits.Utf8Bytes(ch.ToString());\n"
"        __s.Write(d, 0, d.Length);\n"
"    }\n"
"    public void Write(string value)\n"
"    {\n"
"        if (value == null) throw new ArgumentNullException(\"value\");\n"
"        byte[] d = __Bits.Utf8Bytes(value);\n"
"        Write7BitEncodedInt(d.Length);\n"
"        __s.Write(d, 0, d.Length);\n"
"    }\n"
"    public void Write(byte[] buffer)\n"
"    {\n"
"        if (buffer == null) throw new ArgumentNullException(\"buffer\");\n"
"        __s.Write(buffer, 0, buffer.Length);\n"
"    }\n"
"    public void Write(byte[] buffer, int index, int count) { __s.Write(buffer, index, count); }\n"
"    public void Write(char[] chars)\n"
"    {\n"
"        if (chars == null) throw new ArgumentNullException(\"chars\");\n"
"        for (int i = 0; i < chars.Length; i++) Write(chars[i]);\n"
"    }\n"
"    public void Write7BitEncodedInt(int value)\n"
"    {\n"
"        int v = value;\n"
"        while ((v & ~0x7F) != 0)\n"
"        {\n"
"            __s.WriteByte((byte)(v | 0x80));\n"
"            v = (v >> 7) & 0x1FFFFFF;\n"
"        }\n"
"        __s.WriteByte((byte)v);\n"
"    }\n"
"    public int Seek(int offset, SeekOrigin origin) => __s.Seek(offset, origin);\n"
"    public void Flush() { __s.Flush(); }\n"
"    public void Close() { __s.Close(); }\n"
"    public void Dispose() { Close(); }\n"
"}\n"
/* text: UTF-8; StreamReader decodes the whole stream at the start, StreamWriter collects text and writes it on Flush */
"class StreamReader : IDisposable\n"
"{\n"
"    Stream __s;\n"
"    string __text;\n"
"    int __at;\n"
"    public StreamReader(string path) : this(new FileStream(path, FileMode.Open, FileAccess.Read)) { }\n"
"    public StreamReader(Stream stream)\n"
"    {\n"
"        if (stream == null) throw new ArgumentNullException(\"stream\");\n"
"        __s = stream;\n"
"        MemoryStream all = new MemoryStream();\n"
"        stream.CopyTo(all);\n"
"        byte[] d = all.ToArray();\n"
"        int skip = d.Length >= 3 && d[0] == 0xEF && d[1] == 0xBB && d[2] == 0xBF ? 3 : 0;\n"
"        __text = __Bits.Utf8(d, skip, d.Length - skip);\n"
"    }\n"
"    public Stream BaseStream => __s;\n"
"    public bool EndOfStream => __at >= __text.Length;\n"
"    public int Peek() => __at < __text.Length ? __text[__at] : -1;\n"
"    public int Read() => __at < __text.Length ? __text[__at++] : -1;\n"
"    public string ReadLine()\n"
"    {\n"
"        if (__at >= __text.Length) return null;\n"
"        int e = __text.IndexOf('\\n', __at);\n"
"        if (e < 0) e = __text.Length;\n"
"        string line = __text.Substring(__at, e - __at);\n"
"        __at = e + 1;\n"
"        if (line.EndsWith(\"\\r\")) line = line.Substring(0, line.Length - 1);\n"
"        return line;\n"
"    }\n"
"    public string ReadToEnd()\n"
"    {\n"
"        string r = __at < __text.Length ? __text.Substring(__at) : \"\";\n"
"        __at = __text.Length;\n"
"        return r;\n"
"    }\n"
"    public void Close() { __s.Close(); }\n"
"    public void Dispose() { Close(); }\n"
"}\n"
"class StreamWriter : IDisposable\n"
"{\n"
"    Stream __s;\n"
"    string __pend = \"\";\n"
"    public bool AutoFlush;\n"
"    public string NewLine = \"\\n\";\n"
"    public StreamWriter(string path) : this(path, false) { }\n"
"    public StreamWriter(string path, bool append) : this(new FileStream(path, append ? FileMode.Append : FileMode.Create, FileAccess.Write)) { }\n"
"    public StreamWriter(Stream stream)\n"
"    {\n"
"        if (stream == null) throw new ArgumentNullException(\"stream\");\n"
"        __s = stream;\n"
"    }\n"
"    public Stream BaseStream => __s;\n"
"    public void Write(string value) { __pend += value; if (AutoFlush) Flush(); }\n"
"    public void Write(int value) { Write(value.ToString()); }\n"
"    public void Write(float value) { Write(value.ToString()); }\n"
"    public void Write(char value) { Write(value.ToString()); }\n"
"    public void Write(bool value) { Write(value.ToString()); }\n"
"    public void WriteLine() { Write(NewLine); }\n"
"    public void WriteLine(string value) { Write(value + NewLine); }\n"
"    public void WriteLine(int value) { WriteLine(value.ToString()); }\n"
"    public void WriteLine(float value) { WriteLine(value.ToString()); }\n"
"    public void WriteLine(char value) { WriteLine(value.ToString()); }\n"
"    public void WriteLine(bool value) { WriteLine(value.ToString()); }\n"
"    public void Flush()\n"
"    {\n"
"        if (__pend.Length > 0)\n"
"        {\n"
"            byte[] d = __Bits.Utf8Bytes(__pend);\n"
"            __s.Write(d, 0, d.Length);\n"
"            __pend = \"\";\n"
"        }\n"
"        __s.Flush();\n"
"    }\n"
"    public void Close() { Flush(); __s.Close(); }\n"
"    public void Dispose() { Close(); }\n"
"}\n"
"class Encoding\n"
"{\n"
"    static Encoding __utf8, __ascii;\n"
"    bool __isAscii;\n"
"    Encoding(bool ascii) { __isAscii = ascii; }\n"
"    public static Encoding UTF8 { get { if (__utf8 == null) __utf8 = new Encoding(false); return __utf8; } }\n"
"    public static Encoding ASCII { get { if (__ascii == null) __ascii = new Encoding(true); return __ascii; } }\n"
"    public string GetString(byte[] bytes)\n"
"    {\n"
"        if (bytes == null) throw new ArgumentNullException(\"bytes\");\n"
"        return GetString(bytes, 0, bytes.Length);\n"
"    }\n"
"    public string GetString(byte[] bytes, int index, int count) => __isAscii ? __Bits.Ascii(bytes, index, count) : __Bits.Utf8(bytes, index, count);\n"
"    public byte[] GetBytes(string s) => __isAscii ? __Bits.AsciiBytes(s) : __Bits.Utf8Bytes(s);\n"
"    public int GetByteCount(string s) => GetBytes(s).Length;\n"
"}\n"
/* File's methods that give streams (the rest of File is native, lib/file.c) */
"class File\n"
"{\n"
"    public static FileStream OpenRead(string path) => new FileStream(path, FileMode.Open, FileAccess.Read);\n"
"    public static FileStream OpenWrite(string path) => new FileStream(path, FileMode.OpenOrCreate, FileAccess.Write);\n"
"    public static FileStream Create(string path) => new FileStream(path, FileMode.Create, FileAccess.ReadWrite);\n"
"    public static FileStream Open(string path, FileMode mode) => new FileStream(path, mode);\n"
"    public static FileStream Open(string path, FileMode mode, FileAccess access) => new FileStream(path, mode, access);\n"
"    public static StreamReader OpenText(string path) => new StreamReader(path);\n"
"    public static StreamWriter CreateText(string path) => new StreamWriter(path);\n"
"    public static StreamWriter AppendText(string path) => new StreamWriter(path, true);\n"
"}\n";

void lib_register_stream(void) {
    MS_REGISTER(stream_natives);
    ms_register_source(STREAM_SRC);
}
