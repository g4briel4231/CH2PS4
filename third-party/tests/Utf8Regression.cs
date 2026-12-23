// SPDX-License-Identifier: LGPL-3.0-only
// New synthetic regression tests for the CH2PS4 UTF-8 reconstruction.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using MidiCS;
using MidiCS.Events;
using LibForge.Midi;
using LibForge.Util;

internal static class Utf8Regression
{
    private static readonly Encoding Utf8 = new UTF8Encoding(false, true);
    private static readonly Encoding Legacy = Encoding.GetEncoding(1252);
    private static int checks;

    private static void Check(bool condition, string label)
    {
        if (!condition) throw new InvalidDataException("FAIL: " + label);
        ++checks;
        Console.WriteLine("PASS " + label);
    }

    private static byte[] Bytes(Action<MemoryStream> write)
    {
        using (var s = new MemoryStream()) { write(s); return s.ToArray(); }
    }

    private static void WriteBytes(Stream s, byte[] b) { s.Write(b, 0, b.Length); }

    private static void Be(Stream s, uint n, int count)
    {
        for (int shift = 8 * (count - 1); shift >= 0; shift -= 8)
            s.WriteByte((byte)(n >> shift));
    }

    // Independent MIDI VLQ writer, so the expected lengths are not computed
    // using the library under test.
    private static void Vlq(Stream s, uint n)
    {
        var bytes = new List<byte> { (byte)(n & 0x7f) };
        while ((n >>= 7) != 0) bytes.Add((byte)((n & 0x7f) | 0x80));
        bytes.Reverse();
        WriteBytes(s, bytes.ToArray());
    }

    private sealed class TextCase
    {
        public byte Type;
        public string Text;
        public byte[] Encoded;
        public TextCase(byte type, string text, Encoding encoding)
        { Type = type; Text = text; Encoded = encoding.GetBytes(text); }
    }

    private static byte[] RawMidi(IEnumerable<TextCase> texts, bool useUtf8)
    {
        byte[] track = Bytes(s =>
        {
            // 4/4 and 120 BPM at tick zero, then each text one tick later.
            WriteBytes(s, new byte[] { 0, 0xff, 0x58, 4, 4, 2, 24, 8 });
            WriteBytes(s, new byte[] { 0, 0xff, 0x51, 3, 7, 0xa1, 0x20 });
            foreach (var t in texts)
            {
                byte[] b = useUtf8 ? Utf8.GetBytes(t.Text) : t.Encoded;
                WriteBytes(s, new byte[] { 1, 0xff, t.Type });
                Vlq(s, (uint)b.Length);
                WriteBytes(s, b);
            }
            // Non-text sentinels verify parsing resumes at the correct byte.
            WriteBytes(s, new byte[] { 0, 0x90, 60, 100, 0x78, 0x80, 60, 0, 0, 0xff, 0x2f, 0 });
        });
        return Bytes(s =>
        {
            WriteBytes(s, Encoding.ASCII.GetBytes("MThd"));
            Be(s, 6, 4); Be(s, 0, 2); Be(s, 1, 2); Be(s, 480, 2);
            WriteBytes(s, Encoding.ASCII.GetBytes("MTrk"));
            Be(s, (uint)track.Length, 4); WriteBytes(s, track);
        });
    }

    private static void TestMidi(string dir)
    {
        const string accent = "Z\u00f3io, a\u00e7\u00e3o \u00e9 \u00ed \u00f4 \u00fc";
        const string extended = " \u20ac \u201caspas\u201d \u65e5\u672c \U0001f3b8";
        var texts = Enumerable.Range(1, 7)
            .Select(type => new TextCase((byte)type, accent + extended, Utf8)).ToList();
        texts.Add(new TextCase(5, "", Utf8));
        texts.Add(new TextCase(5, new string('x', 125) + "\u00e9", Utf8)); // 127 bytes
        texts.Add(new TextCase(5, new string('x', 126) + "\u00e9", Utf8)); // 128 bytes
        texts.Add(new TextCase(5, new string('\u00e9', 8192), Utf8)); // 16384 bytes / 3-byte VLQ
        // CP1252 smart quotes, euro and accents cannot be read as valid UTF-8.
        foreach (byte kind in Enumerable.Range(1, 7).Select(x => (byte)x))
            texts.Add(new TextCase(kind, "a\u00e7\u00e3o \u201c\u20ac\u201d", Legacy));

        byte[] input = RawMidi(texts, false);
        var midi = MidiFileReader.FromBytes(input);
        var messages = midi.Tracks[0].Messages;
        var actual = messages.OfType<MetaTextEvent>().ToArray();
        Check(actual.Length == texts.Count, "all text meta events parsed");
        for (int i = 0; i < texts.Count; i++)
        {
            var t = texts[i];
            Check(actual[i].Text == t.Text && (byte)actual[i].MetaType == t.Type &&
                  actual[i].DeltaTime == 1, "MIDI meta " + i + " type " + t.Type);
        }
        Check(messages.OfType<NoteOnEvent>().Single().Key == 60 &&
              messages.OfType<NoteOffEvent>().Single().DeltaTime == 120,
              "non-text notes and delta ticks remain intact");
        byte[] output = Bytes(s => MidiFileWriter.WriteSMF(midi, s));
        Check(output.SequenceEqual(RawMidi(texts, true)), "exact UTF-8 SMF bytes including VLQ lengths and no BOM");
        var reloaded = MidiFileReader.FromBytes(output);
        Check(reloaded.Tracks[0].Messages.OfType<MetaTextEvent>().Select(e => e.Text)
            .SequenceEqual(texts.Select(t => t.Text)), "UTF-8 reread after normalization");
        File.WriteAllBytes(Path.Combine(dir, "normalized.mid"), output);
    }

    private static byte[] Prefix(byte[] raw)
    {
        return Bytes(s =>
        {
            // Explicit 32-bit little-endian length.
            uint len = (uint)raw.Length;
            for (int i = 0; i < 4; i++) s.WriteByte((byte)(len >> (8 * i)));
            WriteBytes(s, raw);
            s.WriteByte(0x5a);
        });
    }

    private static void TestBin()
    {
        const string u = "Ol\u00e1 \u00e7\u00f3 \u65e5\u672c \U0001f3b8";
        const string l = "Z\u00f3io \u201c\u20ac\u201d";
        foreach (var pair in new[] { Tuple.Create(u, Utf8), Tuple.Create(l, Legacy), Tuple.Create("", Utf8) })
        {
            using (var s = new MemoryStream(Prefix(pair.Item2.GetBytes(pair.Item1))))
            {
                Check(new BinReader(s).String() == pair.Item1, "RBMid length-prefixed string decoding");
                Check(s.ReadByte() == 0x5a, "RBMid string consumes exact byte length");
            }
        }
        byte[] b = Bytes(s => { new BinWriter(s).Write(u); s.WriteByte(0x5a); });
        Check(b.SequenceEqual(Prefix(Utf8.GetBytes(u))), "RBMid writer UTF-8 byte length");
    }

    private static MidiTrack Track(string name, params IMidiMessage[] content)
    {
        var messages = new List<IMidiMessage> { new TrackName(0, name) };
        messages.AddRange(content);
        messages.Add(new EndOfTrackEvent(0));
        return new MidiTrack(messages, messages.Sum(e => (long)e.DeltaTime), name);
    }

    private static byte[] Repack(RBMid rb)
    { return Bytes(s => RBMidWriter.WriteStream(rb, s)); }

    private static void TestRBMid(string dir)
    {
        const string lyric = "a\u00e7\u00e3o-";
        const string text = "Ol\u00e1 \u201c\u20ac\u201d \u65e5\u672c";
        var tracks = new List<MidiTrack>
        {
            Track("TEMPO", new TimeSignature(0, 4, 2, 24, 8), new TempoEvent(0, 500000)),
            Track("EVENTS", new TextEvent(0, "[music_start]"), new TextEvent(960, "[end]")),
            Track("BEAT", new NoteOnEvent(0, 0, 12, 100), new NoteOffEvent(60, 0, 12, 0)),
            // An unhandled track is copied into the RBMid MIDI resource. It
            // lets us test arbitrary text without chart-authoring constraints.
            Track("UTF8TEST", new TextEvent(10, text), new Lyric(20, lyric),
                  new NoteOnEvent(30, 0, 60, 100), new NoteOffEvent(60, 0, 60, 0))
        };
        var midi = new MidiFile(MidiFormat.MultiTrack, tracks, 480);
        byte[] first = Repack(RBMidConverter.ToRBMid(midi));
        RBMid rb;
        using (var s = new MemoryStream(first)) rb = RBMidReader.ReadStream(s);
        MidiFile recovered = RBMidConverter.ToMid(rb);
        var t = recovered.GetTrackByName("UTF8TEST");
        Check(t != null, "RBMid roundtrip track exists");
        Check(t.Messages.OfType<TextEvent>().Single().Text == text &&
              t.Messages.OfType<Lyric>().Single().Text == lyric, "RBMid roundtrip text and lyric");
        Check(t.Messages.OfType<Lyric>().Single().DeltaTime == 20 &&
              t.Messages.OfType<NoteOffEvent>().Single().DeltaTime == 60, "RBMid roundtrip event timing");
        Check(first.SequenceEqual(Repack(rb)), "RBMid read/write without event recalculation");
        File.WriteAllBytes(Path.Combine(dir, "synthetic.rbmid"), first);
        File.WriteAllBytes(Path.Combine(dir, "synthetic-roundtrip.mid"), Bytes(s => MidiFileWriter.WriteSMF(recovered, s)));
    }

    private static void TestReal(string file, string dir)
    {
        var midi = MidiFileReader.FromBytes(File.ReadAllBytes(file));
        var rb = RBMidConverter.ToRBMid(midi);
        byte[] raw = Repack(rb);
        RBMid read;
        using (var s = new MemoryStream(raw)) read = RBMidReader.ReadStream(s);
        File.WriteAllBytes(Path.Combine(dir, "real.rbmid"), raw);
        File.WriteAllBytes(Path.Combine(dir, "real-roundtrip.mid"),
            Bytes(s => MidiFileWriter.WriteSMF(RBMidConverter.ToMid(read), s)));
        Check(raw.Length > 0, "optional real chart conversion");
    }

    private static void WriteApi(string dir)
    {
        var lines = new List<string>();
        foreach (var asm in new[] { typeof(MidiFile).Assembly, typeof(BinReader).Assembly })
        {
            Console.WriteLine("Loaded " + asm.GetName().Name + " " + asm.GetName().Version +
                              " from " + asm.Location);
            foreach (var t in asm.GetExportedTypes())
            {
                lines.Add(asm.GetName().Name + " TYPE " + t.FullName);
                foreach (var m in t.GetMembers(BindingFlags.Public | BindingFlags.Instance |
                                               BindingFlags.Static | BindingFlags.DeclaredOnly))
                    lines.Add(asm.GetName().Name + " " + t.FullName + " " + m.MemberType + " " + m);
            }
        }
        lines.Sort(StringComparer.Ordinal);
        File.WriteAllLines(Path.Combine(dir, "public-api.txt"), lines, Utf8);
    }

    public static int Main(string[] args)
    {
        try
        {
            if (args.Length != 1 && args.Length != 2)
                throw new ArgumentException("Utf8Regression OUTPUT_DIRECTORY [OPTIONAL_MIDI]");
            Directory.CreateDirectory(args[0]);
            TestMidi(args[0]); TestBin(); TestRBMid(args[0]); WriteApi(args[0]);
            if (args.Length == 2) TestReal(args[1], args[0]);
            Console.WriteLine("UTF-8 regression: " + checks + " checks passed.");
            return 0;
        }
        catch (Exception ex) { Console.Error.WriteLine(ex); return 1; }
    }
}
