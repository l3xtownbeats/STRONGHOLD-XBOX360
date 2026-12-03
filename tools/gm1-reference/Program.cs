using System;
using System.Buffers.Binary;
using System.Globalization;
using System.IO;
using System.Security.Cryptography;
using System.Text;
using Gm1KonverterCrossPlatform.Core.Codecs;
using Gm1KonverterCrossPlatform.Core.Files;
using Gm1KonverterCrossPlatform.Core.Imaging;

internal static class Program
{
    private const string ReferenceRevision = "8402c8ddd232739052ef1de059a031a7b59fdc90";
    private const string ReferenceRepository = "https://github.com/PodeCaradox/Gm1KonverterCrossPlatform";
    private const string ReferenceLicense = "MIT";


    private static int ExportTgx(string inputPath, string outputDirectory)
    {
        try
        {
            byte[] source = File.ReadAllBytes(inputPath);
            string sourceSha = Convert.ToHexString(SHA256.HashData(source)).ToLowerInvariant();
            TgxFile tgx = TgxFile.Read(source);
            Argb1555Image image = TgxCodec.Decode(
                tgx.Data, checked((int)tgx.Width), checked((int)tgx.Height));
            byte[] raw = new byte[checked(image.Pixels.Length * 2)];
            for (int i = 0; i < image.Pixels.Length; i++)
                BinaryPrimitives.WriteUInt16LittleEndian(raw.AsSpan(i * 2), image.Pixels[i]);

            Directory.CreateDirectory(outputDirectory);
            File.WriteAllBytes(Path.Combine(outputDirectory, "image.argb1555"), raw);
            File.WriteAllText(Path.Combine(outputDirectory, "source.txt"),
                "reference_repository=" + ReferenceRepository + Environment.NewLine +
                "reference_revision=" + ReferenceRevision + Environment.NewLine +
                "reference_license=" + ReferenceLicense + Environment.NewLine +
                "source_sha256=" + sourceSha + Environment.NewLine +
                "source_bytes=" + source.Length.ToString(CultureInfo.InvariantCulture) + Environment.NewLine +
                "width=" + tgx.Width.ToString(CultureInfo.InvariantCulture) + Environment.NewLine +
                "height=" + tgx.Height.ToString(CultureInfo.InvariantCulture) + Environment.NewLine +
                "raw_argb1555_sha256=" + Convert.ToHexString(SHA256.HashData(raw)).ToLowerInvariant() + Environment.NewLine,
                new UTF8Encoding(false));

            Console.WriteLine("TGX_REFERENCE_EXPORT_PASS width=" + tgx.Width +
                " height=" + tgx.Height + " source_sha256=" + sourceSha);
            return 0;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine(ex);
            return 1;
        }
    }

    private static int Main(string[] args)
    {
        if (args.Length == 3 && args[0] == "--tgx")
            return ExportTgx(args[1], args[2]);

        if (args.Length != 2)
        {
            Console.Error.WriteLine("usage: Gm1ReferenceExport <input.gm1> <output-directory> OR --tgx <input.tgx> <output-directory>");
            return 2;
        }

        try
        {
            byte[] source = File.ReadAllBytes(args[0]);
            string sourceSha = Convert.ToHexString(SHA256.HashData(source)).ToLowerInvariant();
            Gm1File gm1 = Gm1File.Read(source);
            if ((uint)gm1.DataType != 3u || gm1.Images.Count != 512)
                throw new InvalidDataException("Expected 512 TYPE_TILE records.");

            Directory.CreateDirectory(args[1]);
            var groups = TileObjectCodec.GetGroups(gm1.Images);
            var manifest = new StringBuilder();
            manifest.AppendLine("group,first_image,part_count,width,height,tile_offset_y,raw_argb1555_bytes,sha256");

            int nextImage = 0;
            int groupIndex = 0;
            foreach (var group in groups)
            {
                if (group.FirstImageIndex != nextImage || group.PartCount <= 0)
                    throw new InvalidDataException("Tile-object groups do not partition the image table in order.");

                var rendered = TileObjectCodec.Render(gm1.Images, group);
                byte[] raw = new byte[checked(rendered.Pixels.Length * 2)];
                for (int i = 0; i < rendered.Pixels.Length; i++)
                    BinaryPrimitives.WriteUInt16LittleEndian(raw.AsSpan(i * 2), rendered.Pixels[i]);

                string name = "group_" + groupIndex.ToString("D4", CultureInfo.InvariantCulture) + ".argb1555";
                File.WriteAllBytes(Path.Combine(args[1], name), raw);
                string sha = Convert.ToHexString(SHA256.HashData(raw)).ToLowerInvariant();
                manifest.Append(groupIndex.ToString(CultureInfo.InvariantCulture)).Append(',')
                    .Append(group.FirstImageIndex.ToString(CultureInfo.InvariantCulture)).Append(',')
                    .Append(group.PartCount.ToString(CultureInfo.InvariantCulture)).Append(',')
                    .Append(rendered.Width.ToString(CultureInfo.InvariantCulture)).Append(',')
                    .Append(rendered.Height.ToString(CultureInfo.InvariantCulture)).Append(',')
                    .Append(gm1.Images[group.FirstImageIndex].Header.TileOffset.ToString(CultureInfo.InvariantCulture)).Append(',')
                    .Append(raw.Length.ToString(CultureInfo.InvariantCulture)).Append(',')
                    .AppendLine(sha);

                nextImage += group.PartCount;
                groupIndex++;
            }

            if (nextImage != gm1.Images.Count)
                throw new InvalidDataException("Not every GM1 image belongs to exactly one rendered group.");

            File.WriteAllText(Path.Combine(args[1], "manifest.csv"), manifest.ToString(), new UTF8Encoding(false));
            File.WriteAllText(Path.Combine(args[1], "source.txt"),
                "reference_repository=" + ReferenceRepository + Environment.NewLine +
                "reference_revision=" + ReferenceRevision + Environment.NewLine +
                "reference_license=" + ReferenceLicense + Environment.NewLine +
                "source_sha256=" + sourceSha + Environment.NewLine +
                "source_bytes=" + source.Length.ToString(CultureInfo.InvariantCulture) + Environment.NewLine +
                "type_tile_records=" + gm1.Images.Count.ToString(CultureInfo.InvariantCulture) + Environment.NewLine +
                "rendered_groups=" + groupIndex.ToString(CultureInfo.InvariantCulture) + Environment.NewLine,
                new UTF8Encoding(false));

            Console.WriteLine("REFERENCE_EXPORT_PASS records=" + gm1.Images.Count +
                " groups=" + groupIndex + " source_sha256=" + sourceSha);
            return 0;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine(ex);
            return 1;
        }
    }
}
