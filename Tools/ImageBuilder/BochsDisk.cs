using System.Buffers.Binary;
using System.Text;

namespace ImageBuilder
{
    /// <summary>
    /// Creates an empty hard disk for Bochs, not formatted. It is in the "growing" format, which only contains the parts of the
    /// disk that have been written to. Bochs' own tool "bximage" creates the same files, but always waits for a key.
    /// </summary>
    internal static class BochsDisk
    {
        private const int SectorSize = 512;
        private const int HeaderSize = 512;

        /// <summary>The size must be the same as in Bochs.bxrc.</summary>
        public static void Create(string imagePath, int cylinders, int heads, int sectors)
        {
            long size = (long)cylinders * heads * sectors * SectorSize;
            if (size <= 0)
            {
                throw new ImageException("The size of the disk is not valid.");
            }

            //The disk is divided into extents, each with a bitmap of its sectors. Like bximage, this doubles the number of
            //extents and their size in turn, until the disk fits.
            int extents = 512;
            int bitmapSize = 1;
            bool moreExtents = true;
            while ((long)extents * GetExtentSize(bitmapSize) < size)
            {
                if (moreExtents)
                {
                    extents *= 2;
                }
                else
                {
                    bitmapSize *= 2;
                }
                moreExtents = !moreExtents;
            }

            byte[] image = new byte[HeaderSize + extents * 4];
            var header = image.AsSpan(0, HeaderSize);
            Encoding.ASCII.GetBytes("Bochs Virtual HD Image", header);
            Encoding.ASCII.GetBytes("Redolog", header[32..]);
            Encoding.ASCII.GetBytes("Growing", header[48..]);
            BinaryPrimitives.WriteInt32LittleEndian(header[64..], 0x00020000);      //Version 2.0.
            BinaryPrimitives.WriteInt32LittleEndian(header[68..], HeaderSize);
            BinaryPrimitives.WriteInt32LittleEndian(header[72..], extents);
            BinaryPrimitives.WriteInt32LittleEndian(header[76..], bitmapSize);
            BinaryPrimitives.WriteInt32LittleEndian(header[80..], GetExtentSize(bitmapSize));
            BinaryPrimitives.WriteInt64LittleEndian(header[88..], size);

            //Where each extent is in the file: nowhere, nothing has been written yet.
            image.AsSpan(HeaderSize).Fill(0xFF);

            //Never replaces a disk, it could have files.
            using var stream = new FileStream(imagePath, FileMode.CreateNew, FileAccess.Write);
            stream.Write(image);
        }

        /// <summary>The bitmap has a bit for each sector.</summary>
        private static int GetExtentSize(int bitmapSize)
        {
            return bitmapSize * 8 * SectorSize;
        }
    }
}
