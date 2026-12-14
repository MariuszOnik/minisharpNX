/* MiniSharp - built-in library (layer 2): classes that do not depend on the platform.
 * The host calls lib_register_all() once before the first ms_compile. */
#ifndef MS_LIB_H
#define MS_LIB_H

/* Where Console.Write/WriteLine go. The host sets it (3DS: the terminal on screen); NULL = stdout. */
void lib_set_output(void (*write)(const char* s));
/* The character grid (lib/textgrid.h) the host shows as the console: Write goes into it too, and Console.Clear,
 * SetCursorPosition and ResetColor work on it. NULL (the default) = no grid: those three do nothing. */
struct TextGrid;
void lib_console_set_grid(struct TextGrid* g);
struct TextGrid* lib_console_grid(void);
/* The folder relative paths start from (File.ReadAllBytes("x.bin"), Gfx.LoadImage("hero.png")): the program's
 * folder (a project) or the folder of its .cs file. lib_path: name with that folder in front (absolute names as they are). */
void lib_set_dir(const char* dir);
void lib_path(const char* name, char* out, int cap);
/* Studio: fn(name, full) for every path a program uses (File, Directory, Gfx.LoadImage, Audio), to show what a game
 * takes from outside its project (PLAN-STUDIO krok 2); NULL = off. */
void lib_set_path_watch(void (*fn)(const char* name, const char* full));

/* One function per class group; lib_register_all calls them in the old natives.c order. */
void lib_register_console(void);    /* Console */
void lib_register_math(void);       /* Math, Mathf (+ PI, E, Deg2Rad…) */
void lib_register_random(void);     /* Random */
void lib_register_strings(void);    /* string methods, string.IsNullOrEmpty */
void lib_register_convert(void);    /* int/float.Parse, int.MaxValue/MinValue, char.IsDigit… */
void lib_register_gfx(void);        /* Gfx, Color, Screen, Input, Btn, Time, App (lib/gfx.h: the platform gives a backend) */
void lib_register_vector(void);     /* Vector2, Vector3 (Unity-like structs written in MiniSharp, lib/vector.c) */
void lib_register_exception(void);  /* Exception, ArgumentException, NullReferenceException... (C# text, lib/exception.c) */
void lib_register_file(void);       /* File, Directory (lib/file.c) */
void lib_register_stream(void);     /* Stream, MemoryStream, FileStream, BinaryReader/Writer, StreamReader/Writer, Encoding, Array.Copy */
void lib_register_compress(void);   /* DeflateStream, ZLibStream, GZipStream, InvalidDataException, Png (lib/compress.c) */
void lib_register_linq(void);       /* Enumerable: Where, Select, OrderBy, ToList, Sum... (C# text, lib/linq.c) */
void lib_register_format(void);    /* string.Format, x.ToString("F2"), {x:F2}, StringBuilder (lib/format.c) */
void lib_register_collections(void); /* HashSet<T> (C# text, lib/collections.c) */
void lib_register_json(void);       /* JsonSerializer, JsonSerializerOptions, JsonException (lib/json.c) */
void lib_register_audio(void);      /* Audio, Wave (lib/audio.h: the host plays lib_audio_mix) */
void lib_register_gui(void);        /* Gui: windows and buttons for programs (lib/gui.h: the host gives a backend) */
void lib_register_all(void);
/* List<T> and Dictionary<K,V> are part of the language (lang/vm.c), not of these tables. */

#endif
