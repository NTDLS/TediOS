using System.Buffers.Binary;
using System.Text;

namespace FileTransfer.Protocol
{
    /// <summary>
    /// What goes into a packet, in order. Numbers are little-endian, strings are a uint length and their bytes
    /// (Latin-1, like TediOS), blocks are a uint length and the bytes.
    /// </summary>
    public sealed class PacketWriter
    {
        private byte[] _buffer = new byte[256];
        private int _length;

        public int Length => _length;
        public ReadOnlySpan<byte> Data => _buffer.AsSpan(0, _length);

        private Span<byte> Take(int count)
        {
            if (_length + count > _buffer.Length)
            {
                Array.Resize(ref _buffer, Math.Max(_buffer.Length * 2, _length + count));
            }
            var span = _buffer.AsSpan(_length, count);
            _length += count;
            return span;
        }

        public PacketWriter Byte(byte value) { Take(1)[0] = value; return this; }
        public PacketWriter Bool(bool value) => Byte(value ? (byte)1 : (byte)0);
        public PacketWriter UShort(ushort value) { BinaryPrimitives.WriteUInt16LittleEndian(Take(2), value); return this; }
        public PacketWriter UInt(uint value) { BinaryPrimitives.WriteUInt32LittleEndian(Take(4), value); return this; }
        public PacketWriter Bytes(ReadOnlySpan<byte> value) { value.CopyTo(Take(value.Length)); return this; }
        public PacketWriter Block(ReadOnlySpan<byte> value) => UInt((uint)value.Length).Bytes(value);
        public PacketWriter String(string value) => Block(Encoding.Latin1.GetBytes(value));
    }

    /// <summary>Takes the values out of a packet, in the order they were put in.</summary>
    public sealed class PacketReader
    {
        private readonly byte[] _data;
        private int _position;

        public PacketReader(MessageType type, uint id, byte[] data)
        {
            Type = type;
            Id = id;
            _data = data;
        }

        public MessageType Type { get; }
        public uint Id { get; }
        public int Remaining => _data.Length - _position;

        private ReadOnlySpan<byte> Take(int count)
        {
            if (count < 0 || count > Remaining)
            {
                throw new InvalidDataException("The packet from the server is shorter than expected.");
            }
            var span = _data.AsSpan(_position, count);
            _position += count;
            return span;
        }

        public byte Byte() => Take(1)[0];
        public bool Bool() => Byte() != 0;
        public ushort UShort() => BinaryPrimitives.ReadUInt16LittleEndian(Take(2));
        public uint UInt() => BinaryPrimitives.ReadUInt32LittleEndian(Take(4));
        public ulong UInt64() => BinaryPrimitives.ReadUInt64LittleEndian(Take(8));
        public byte[] Bytes(int count) => Take(count).ToArray();
        public ReadOnlySpan<byte> Block() => Take(checked((int)UInt()));
        public string String() => Encoding.Latin1.GetString(Block());

        /// <summary>SYSFILETIME: ushort year, then month, day, hour, minute, second and a 0.</summary>
        public DateTime? Time()
        {
            ushort year = UShort();
            var rest = Take(6);
            try
            {
                return year == 0 ? null : new DateTime(year, rest[0], rest[1], rest[2], rest[3], rest[4]);
            }
            catch (ArgumentOutOfRangeException)
            {
                return null;
            }
        }
    }
}
