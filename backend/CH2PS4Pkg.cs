using System;
using System.IO;
using System.Text;
using LibOrbisPkg.GP4;
using LibOrbisPkg.PKG;

// Internal managed bridge. Native CLI validates inputs and atomically
// publishes only a package that passes all library checks.
internal static class CH2PS4Pkg
{
    private static void Validate(string filename, string expected)
    {
        using (var stream = File.OpenRead(filename))
        {
            if (stream.Length < 4 || stream.ReadByte() != 0x7f ||
                stream.ReadByte() != 0x43 || stream.ReadByte() != 0x4e ||
                stream.ReadByte() != 0x54)
                throw new InvalidDataException("Invalid PKG signature.");
            stream.Position = 0;
            var pkg = new PkgReader(stream).ReadPkg();
            if (expected != null && !String.Equals(pkg.Header.content_id, expected, StringComparison.Ordinal))
                throw new InvalidDataException("PKG content ID does not match GP4.");
            if (pkg.Header.package_size != (ulong)stream.Length)
                throw new InvalidDataException("PKG size does not match header.");
            Console.WriteLine("PKG Content ID: " + pkg.Header.content_id);
            Console.WriteLine("PKG content type: " + pkg.Header.content_type);
            Console.WriteLine("PKG size: " + stream.Length);
            stream.Position = 0;
            int total = 0, passed = 0;
            foreach (var result in new PkgValidator(pkg).Validate(stream))
            {
                ++total;
                string status = result.Item2.ToString();
                Console.WriteLine(result.Item1.Name + ": " + status);
                if (status == "Ok") ++passed;
            }
            Console.WriteLine("PKG validation: " + passed + "/" + total + " passed.");
            if (total == 0 || passed != total)
                throw new InvalidDataException("PKG validation did not fully pass.");
        }
    }

    private static void Pack(string gp4Folder, string output, string expected)
    {
        string dir = Path.GetFullPath(gp4Folder);
        Gp4Project project;
        using (var stream = File.OpenRead(Path.Combine(dir, "project.gp4")))
            project = Gp4Project.ReadFrom(stream);
        foreach (var result in Gp4Validator.ValidateProject(project, dir))
        {
            Console.WriteLine(result.Type + ": " + result.Message);
            if (result.Type.ToString() == "Fatal")
                throw new InvalidDataException("GP4 validation failed.");
        }
        var props = PkgProperties.FromGp4(project, dir);
        if (props.VolumeType != VolumeType.pkg_ps4_ac_data ||
            !String.Equals(props.ContentId, expected, StringComparison.Ordinal))
            throw new InvalidDataException("Unsupported GP4 content type or ID.");
        // Use the exact filename overload tested with The Emptiness Machine.
        // Native CLI provides a fresh randomly named staging directory.
        if (File.Exists(output) || Directory.Exists(output))
            throw new IOException("Output already exists.");
        new PkgBuilder(props).Write(output, Console.WriteLine);
        Validate(output, expected);
    }

    public static int Main(string[] args)
    {
        Console.OutputEncoding = new UTF8Encoding(false);
        try
        {
            if (args.Length == 1 && args[0] == "--version")
                Console.WriteLine("CH2PS4Pkg 0.3.0-alpha.2");
            else if (args.Length == 4 && args[0] == "pack")
                Pack(args[1], args[2], args[3]);
            else if (args.Length == 2 && args[0] == "validate")
                Validate(args[1], null);
            else throw new ArgumentException("Usage: CH2PS4Pkg pack GP4_DIR PKG CONTENT_ID | validate PKG");
            return 0;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine("CH2PS4Pkg error: " + ex);
            return 1;
        }
    }
}
