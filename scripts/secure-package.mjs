#!/usr/bin/env node
/**
 * SINCGARS 加密包生成工具（与前端 src/utils/securePackage.js 配套）
 *
 * 格式 v1（大端）：
 *   0..7    Magic "SINCENC1"
 *   8       版本号 1
 *   9       包类型 1=跳频集(hopset) / 2=密钥库(keyset)
 *   10..13  PBKDF2 迭代次数 uint32（默认 100000）
 *   14..29  Salt 16 字节
 *   30..41  IV 12 字节
 *   42..    AES-256-GCM 密文（末尾 16 字节为认证标签）
 *
 * 用法：
 *   node scripts/secure-package.mjs --samples
 *   node scripts/secure-package.mjs <输出文件> <密码> <hopset|keyset> [载荷JSON]
 *
 * 样例：
 *   docs/samples/hopset_ch04.enc  密码 hop-2026
 *   docs/samples/keyset_2026.enc  密码 key-2026
 */
import { createCipheriv, pbkdf2Sync, randomBytes } from 'node:crypto'
import { mkdirSync, writeFileSync } from 'node:fs'
import { dirname, join } from 'node:path'
import { fileURLToPath } from 'node:url'

const MAGIC = 'SINCENC1'
const VERSION = 1
const TYPES = { hopset: 1, keyset: 2 }
const DEFAULT_ITERATIONS = 100000
const HEADER_LENGTH = 8 + 1 + 1 + 4 + 16 + 12
const rootDir = join(dirname(fileURLToPath(import.meta.url)), '..')

export function sealPackage(payload, password, kind, iterations = DEFAULT_ITERATIONS) {
    if (!TYPES[kind]) throw new Error(`未知包类型：${kind}`)
    if (!password) throw new Error('密码不能为空')

    const data = { ...payload, kind }
    const salt = randomBytes(16)
    const iv = randomBytes(12)
    const key = pbkdf2Sync(Buffer.from(password, 'utf8'), salt, iterations, 32, 'sha256')
    const cipher = createCipheriv('aes-256-gcm', key, iv)
    const ciphertext = Buffer.concat([
        cipher.update(Buffer.from(JSON.stringify(data), 'utf8')),
        cipher.final(),
        cipher.getAuthTag(),
    ])

    const header = Buffer.alloc(HEADER_LENGTH)
    header.write(MAGIC, 0, 'ascii')
    header[8] = VERSION
    header[9] = TYPES[kind]
    header.writeUInt32BE(iterations, 10)
    salt.copy(header, 14)
    iv.copy(header, 30)
    return Buffer.concat([header, ciphertext])
}

function writePackage(outputPath, password, kind, payload) {
    const fullPath = join(rootDir, outputPath)
    mkdirSync(dirname(fullPath), { recursive: true })
    writeFileSync(fullPath, sealPackage(payload, password, kind))
    console.log(`已生成 ${outputPath}（类型 ${kind}，密码 ${password}）`)
}

const args = process.argv.slice(2)
if (args[0] === '--samples') {
    writePackage('docs/samples/hopset_ch04.enc', 'hop-2026', 'hopset', {
        fileName: 'hopset_ch04.enc',
        channel: 4,
        freqCount: 232,
        freqs: [30000, 30025, 30050, 30075],
    })
    writePackage('docs/samples/keyset_2026.enc', 'key-2026', 'keyset', {
        fileName: 'keyset_2026.enc',
        version: 7,
        keyCount: 2,
        note: 'TSK / TEK 演示密钥包',
    })
} else {
    const [output, password, kind = 'hopset', payloadJson = '{}'] = args
    if (!output || !password) {
        console.error('用法：node scripts/secure-package.mjs <输出文件> <密码> <hopset|keyset> [载荷JSON]')
        console.error('      node scripts/secure-package.mjs --samples')
        process.exit(1)
    }
    let payload
    try {
        payload = JSON.parse(payloadJson)
    } catch (error) {
        console.error('载荷JSON 解析失败：', error.message)
        process.exit(1)
    }
    writePackage(output, password, kind, payload)
}
