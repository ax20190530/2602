/**
 * SINCGARS 加密包本地解密校验（AES-256-GCM + PBKDF2-SHA256）
 *
 * 文件格式 v1（大端）：
 *   0..7    Magic "SINCENC1"
 *   8       版本号 1
 *   9       包类型 1=跳频集(hopset) / 2=密钥库(keyset)
 *   10..13  PBKDF2 迭代次数 uint32
 *   14..29  Salt 16 字节
 *   30..41  IV 12 字节
 *   42..    AES-GCM 密文（末尾 16 字节为认证标签）
 *
 * 密码只在浏览器本地用于派生密钥，不上传、不落库。
 */
import { gcm } from '@noble/ciphers/aes.js'
import { pbkdf2Async } from '@noble/hashes/pbkdf2.js'
import { sha256 } from '@noble/hashes/sha2.js'

export const PACKAGE_MAGIC = 'SINCENC1'
export const PACKAGE_VERSION = 1
export const PACKAGE_KINDS = {
    HOPSET: { code: 1, label: '加密跳频集文件' },
    KEYSET: { code: 2, label: '加密密钥文件' },
}

const HEADER_LENGTH = 8 + 1 + 1 + 4 + 16 + 12
const GCM_TAG_LENGTH = 16
const MIN_ITERATIONS = 1000
const MAX_ITERATIONS = 2000000
const textEncoder = new TextEncoder()
const textDecoder = new TextDecoder()

export class SecurePackageError extends Error {
    constructor(message) {
        super(message)
        this.name = 'SecurePackageError'
    }
}

function readUint32BE(bytes, offset) {
    return ((bytes[offset] << 24) | (bytes[offset + 1] << 16) | (bytes[offset + 2] << 8) | bytes[offset + 3]) >>> 0
}

function toBytes(input) {
    if (input instanceof Uint8Array) return input
    if (input instanceof ArrayBuffer) return new Uint8Array(input)
    if (ArrayBuffer.isView(input)) return new Uint8Array(input.buffer, input.byteOffset, input.byteLength)
    throw new SecurePackageError('无法读取加密文件内容')
}

/**
 * 使用密码尝试解密并校验加密包。
 * @param {ArrayBuffer|Uint8Array} input 加密包字节
 * @param {string} password 文件解密密码
 * @param {'hopset'|'keyset'} expectedKind 期望的包类型
 * @returns {Promise<object>} 解密后的载荷 JSON
 */
export async function decryptSecurePackage(input, password, expectedKind) {
    const bytes = toBytes(input)
    if (!password || !password.trim()) {
        throw new SecurePackageError('请先输入加密文件密码')
    }
    if (bytes.length < HEADER_LENGTH + GCM_TAG_LENGTH) {
        throw new SecurePackageError('文件不是有效的加密包或已损坏')
    }

    for (let i = 0; i < PACKAGE_MAGIC.length; i += 1) {
        if (bytes[i] !== PACKAGE_MAGIC.charCodeAt(i)) {
            throw new SecurePackageError('文件不是有效的 SINCGARS 加密包')
        }
    }
    if (bytes[8] !== PACKAGE_VERSION) {
        throw new SecurePackageError(`不支持的加密包版本：${bytes[8]}`)
    }

    const kind = PACKAGE_KINDS[String(expectedKind || '').toUpperCase()]
    if (expectedKind && !kind) {
        throw new SecurePackageError('未知的加密包类型')
    }
    const actualType = bytes[9]
    if (expectedKind && actualType !== kind.code) {
        const actualKind = Object.values(PACKAGE_KINDS).find(item => item.code === actualType)
        throw new SecurePackageError(
            actualKind ? `文件类型不匹配：请选择${kind.label}（当前为${actualKind.label}）` : '文件类型不匹配',
        )
    }

    const iterations = readUint32BE(bytes, 10)
    if (iterations < MIN_ITERATIONS || iterations > MAX_ITERATIONS) {
        throw new SecurePackageError('加密包参数异常，无法解密')
    }
    const salt = bytes.slice(14, 30)
    const iv = bytes.slice(30, 42)
    const ciphertext = bytes.slice(42)

    let plaintext
    try {
        const key = await pbkdf2Async(sha256, textEncoder.encode(password), salt, {
            c: iterations,
            dkLen: 32,
        })
        plaintext = gcm(key, iv).decrypt(ciphertext)
    } catch (error) {
        throw new SecurePackageError('文件密码错误，无法解密该加密文件')
    }

    let payload
    try {
        payload = JSON.parse(textDecoder.decode(plaintext))
    } catch (error) {
        throw new SecurePackageError('加密包内容格式不正确')
    }
    if (!payload || typeof payload !== 'object' || (expectedKind && payload.kind !== expectedKind)) {
        throw new SecurePackageError(`加密包内容与${kind ? kind.label : '文件'}不匹配`)
    }
    return payload
}
