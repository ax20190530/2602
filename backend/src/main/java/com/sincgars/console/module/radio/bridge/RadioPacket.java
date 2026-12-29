package com.sincgars.console.module.radio.bridge;

import java.io.*;
import java.util.UUID;
import java.util.zip.CRC32;

/** 单次数据发送的业务负载。长度不含算法尾部填充，CRC 覆盖头与正文。 */
public final class RadioPacket {
    private static final int MAGIC = 0x53433201;
    public static final int MESSAGE = 1, START = 2, PART = 3, END = 4, CANCEL = 5;
    public static final int BLOCK = 1024;
    public final int kind, seq;
    public final String source, id;
    public final byte[] payload;

    public RadioPacket(int kind, String source, String id, int seq, byte[] payload) {
        this.kind = kind;
        this.source = source;
        this.id = id;
        this.seq = seq;
        this.payload = payload;
    }

    public byte[] encode() throws IOException {
        ByteArrayOutputStream buf = new ByteArrayOutputStream();
        DataOutputStream out = new DataOutputStream(buf);
        out.writeInt(MAGIC);
        out.writeByte(kind);
        out.writeUTF(source);
        UUID uuid = UUID.fromString(id);
        out.writeLong(uuid.getMostSignificantBits());
        out.writeLong(uuid.getLeastSignificantBits());
        out.writeInt(seq);
        out.writeInt(payload.length);
        out.write(payload);
        CRC32 crc = new CRC32();
        crc.update(buf.toByteArray());
        out.writeInt((int)crc.getValue());
        return buf.toByteArray();
    }

    public static RadioPacket decode(byte[] bytes) throws IOException {
        DataInputStream in = new DataInputStream(new ByteArrayInputStream(bytes));
        if (in.readInt() != MAGIC) throw new IOException("未知业务协议");
        int kind = in.readUnsignedByte();
        String source = in.readUTF();
        String id = new UUID(in.readLong(), in.readLong()).toString();
        int seq = in.readInt(), size = in.readInt();
        if (!source.matches("[0-9]{1,16}") || kind < MESSAGE || kind > CANCEL || seq < 0 ||
                size < 0 || size > (kind == MESSAGE ? 131072 : 2048) || size > in.available()-4)
            throw new IOException("业务头不合法");
        byte[] body = new byte[size];
        in.readFully(body);
        CRC32 crc = new CRC32();
        crc.update(bytes, 0, bytes.length - in.available());
        if ((int)crc.getValue() != in.readInt()) throw new IOException("业务分片校验失败");
        return new RadioPacket(kind, source, id, seq, body);
    }
}
