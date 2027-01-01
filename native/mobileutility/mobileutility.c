#ifdef AES_FREESTANDING
typedef unsigned char uint8_t;
typedef unsigned int uint32_t;
typedef unsigned long size_t;
#ifndef NULL
#define NULL ((void *)0)
#endif
void *malloc(size_t);
void *calloc(size_t, size_t);
void free(void *);
void *memcpy(void *, const void *, size_t);
size_t strlen(const char *);
#else
#include <jni.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#endif

/* AES-256-CBC compatible implementation for MHControl's MobileUtility. */
#define AES_BLOCK 16
#define AES_KEY_BYTES 32
#define AES_ROUNDS 14

static const uint8_t sbox[256] = {
    0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
    0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
    0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
    0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
    0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
    0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
    0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
    0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
    0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
    0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
    0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
    0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
    0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
    0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
    0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
    0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16
};

static const uint8_t rcon[11] = {
    0x8d,0x01,0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x1b,0x36
};

/* Matches MobileUtility's fixed prefix key. Prefix is 32 ASCII bytes, so the
   key argument appended by the original code is always truncated away. */
static const uint8_t fixed_key[32] = {
    '&','j','g','3','*','n','d','$','p','&','w','m','#','3','9','x',
    '@','d','i','m','8','3','F','0','e','7','2','K','g','^','$','l'
};

static const uint8_t fixed_iv[16] = {
    0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,
    0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f
};

static uint8_t xtime(uint8_t x) {
    return (uint8_t)((x << 1) ^ ((x & 0x80) ? 0x1b : 0x00));
}

static uint8_t gmul(uint8_t a, uint8_t b) {
    uint8_t p = 0;
    for (int i = 0; i < 8; i++) {
        if (b & 1) p ^= a;
        a = xtime(a);
        b >>= 1;
    }
    return p;
}

static void key_expand_256(uint8_t roundKey[240], const uint8_t key[32]) {
    const int nk = 8;
    for (int i = 0; i < nk * 4; i++) roundKey[i] = key[i];
    for (int i = nk; i < 4 * (AES_ROUNDS + 1); i++) {
        uint8_t t[4];
        int p = (i - 1) * 4;
        t[0] = roundKey[p]; t[1] = roundKey[p + 1];
        t[2] = roundKey[p + 2]; t[3] = roundKey[p + 3];
        if (i % nk == 0) {
            uint8_t u = t[0];
            t[0] = sbox[t[1]] ^ rcon[i / nk];
            t[1] = sbox[t[2]];
            t[2] = sbox[t[3]];
            t[3] = sbox[u];
        } else if (nk > 6 && (i % nk) == 4) {
            t[0] = sbox[t[0]]; t[1] = sbox[t[1]];
            t[2] = sbox[t[2]]; t[3] = sbox[t[3]];
        }
        int q = (i - nk) * 4;
        for (int j = 0; j < 4; j++) roundKey[i * 4 + j] = roundKey[q + j] ^ t[j];
    }
}

static void add_round_key(uint8_t s[16], const uint8_t *rk, int round) {
    for (int i = 0; i < 16; i++) s[i] ^= rk[round * 16 + i];
}

static void sub_bytes(uint8_t s[16]) {
    for (int i = 0; i < 16; i++) s[i] = sbox[s[i]];
}

static void shift_rows(uint8_t s[16]) {
    uint8_t t[16];
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++)
            t[4 * c + r] = s[4 * ((c + r) & 3) + r];
    memcpy(s, t, 16);
}

static void inv_shift_rows(uint8_t s[16]) {
    uint8_t t[16];
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++)
            t[4 * c + r] = s[4 * ((c - r + 4) & 3) + r];
    memcpy(s, t, 16);
}

static void mix_columns(uint8_t s[16]) {
    for (int c = 0; c < 4; c++) {
        uint8_t *a = s + 4 * c;
        uint8_t a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
        a[0] = (uint8_t)(gmul(a0,2) ^ gmul(a1,3) ^ a2 ^ a3);
        a[1] = (uint8_t)(a0 ^ gmul(a1,2) ^ gmul(a2,3) ^ a3);
        a[2] = (uint8_t)(a0 ^ a1 ^ gmul(a2,2) ^ gmul(a3,3));
        a[3] = (uint8_t)(gmul(a0,3) ^ a1 ^ a2 ^ gmul(a3,2));
    }
}

static void inv_mix_columns(uint8_t s[16]) {
    for (int c = 0; c < 4; c++) {
        uint8_t *a = s + 4 * c;
        uint8_t a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
        a[0] = (uint8_t)(gmul(a0,14) ^ gmul(a1,11) ^ gmul(a2,13) ^ gmul(a3,9));
        a[1] = (uint8_t)(gmul(a0,9) ^ gmul(a1,14) ^ gmul(a2,11) ^ gmul(a3,13));
        a[2] = (uint8_t)(gmul(a0,13) ^ gmul(a1,9) ^ gmul(a2,14) ^ gmul(a3,11));
        a[3] = (uint8_t)(gmul(a0,11) ^ gmul(a1,13) ^ gmul(a2,9) ^ gmul(a3,14));
    }
}

static void inv_sub_bytes(uint8_t s[16]) {
    uint8_t inv[256];
    for (int i = 0; i < 256; i++) inv[sbox[i]] = (uint8_t)i;
    for (int i = 0; i < 16; i++) s[i] = inv[s[i]];
}

static void aes_encrypt_block(const uint8_t in[16], uint8_t out[16], const uint8_t rk[240]) {
    uint8_t s[16];
    memcpy(s, in, 16);
    add_round_key(s, rk, 0);
    for (int round = 1; round < AES_ROUNDS; round++) {
        sub_bytes(s);
        shift_rows(s);
        mix_columns(s);
        add_round_key(s, rk, round);
    }
    sub_bytes(s);
    shift_rows(s);
    add_round_key(s, rk, AES_ROUNDS);
    memcpy(out, s, 16);
}

static void aes_decrypt_block(const uint8_t in[16], uint8_t out[16], const uint8_t rk[240]) {
    uint8_t s[16];
    memcpy(s, in, 16);
    add_round_key(s, rk, AES_ROUNDS);
    for (int round = AES_ROUNDS - 1; round > 0; round--) {
        inv_shift_rows(s);
        inv_sub_bytes(s);
        add_round_key(s, rk, round);
        inv_mix_columns(s);
    }
    inv_shift_rows(s);
    inv_sub_bytes(s);
    add_round_key(s, rk, 0);
    memcpy(out, s, 16);
}

static int base64_value(unsigned char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    if (c == '-') return 62; /* tolerate URL-safe input */
    if (c == '_') return 63;
    return -1;
}

static char *base64_encode(const uint8_t *in, size_t len) {
    static const char *tab = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t out_len = ((len + 2) / 3) * 4;
    char *out = (char *)malloc(out_len + 1);
    if (!out) return NULL;
    size_t i = 0, o = 0;
    while (i < len) {
        size_t remain = len - i;
        uint32_t v = (uint32_t)in[i] << 16;
        if (remain > 1) v |= (uint32_t)in[i + 1] << 8;
        if (remain > 2) v |= (uint32_t)in[i + 2];
        out[o++] = tab[(v >> 18) & 63];
        out[o++] = tab[(v >> 12) & 63];
        out[o++] = remain > 1 ? tab[(v >> 6) & 63] : '=';
        out[o++] = remain > 2 ? tab[v & 63] : '=';
        i += 3;
    }
    out[o] = '\0';
    return out;
}

static uint8_t *base64_decode(const char *in, size_t in_len, size_t *out_len) {
    uint8_t *out = (uint8_t *)malloc((in_len / 4 + 2) * 3 + 4);
    if (!out) return NULL;
    size_t o = 0;
    int vals[4];
    int count = 0;
    for (size_t i = 0; i < in_len; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c == '=') break;
        int v = base64_value(c);
        if (v < 0) continue; /* ignore whitespace or unknown separators */
        vals[count++] = v;
        if (count == 4) {
            out[o++] = (uint8_t)((vals[0] << 2) | (vals[1] >> 4));
            out[o++] = (uint8_t)((vals[1] << 4) | (vals[2] >> 2));
            out[o++] = (uint8_t)((vals[2] << 6) | vals[3]);
            count = 0;
        }
    }
    if (count == 2) {
        out[o++] = (uint8_t)((vals[0] << 2) | (vals[1] >> 4));
    } else if (count == 3) {
        out[o++] = (uint8_t)((vals[0] << 2) | (vals[1] >> 4));
        out[o++] = (uint8_t)((vals[1] << 4) | (vals[2] >> 2));
    }
    *out_len = o;
    return out;
}

static char *aes_cbc_encrypt_b64(const uint8_t *in, size_t len, size_t *out_len) {
    if (len == 0) {
        char *empty = (char *)malloc(1);
        if (!empty) return NULL;
        empty[0] = '\0';
        *out_len = 0;
        return empty;
    }
    size_t padded_len = ((len + 15) / 16) * 16;
    uint8_t *padded = (uint8_t *)calloc(padded_len, 1);
    if (!padded) return NULL;
    memcpy(padded, in, len);
    uint8_t *cipher = (uint8_t *)malloc(padded_len);
    if (!cipher) { free(padded); return NULL; }
    uint8_t rk[240];
    key_expand_256(rk, fixed_key);
    uint8_t prev[16];
    memcpy(prev, fixed_iv, 16);
    for (size_t off = 0; off < padded_len; off += 16) {
        uint8_t block[16];
        for (int i = 0; i < 16; i++) block[i] = (uint8_t)(padded[off + i] ^ prev[i]);
        aes_encrypt_block(block, cipher + off, rk);
        memcpy(prev, cipher + off, 16);
    }
    free(padded);
    char *b64 = base64_encode(cipher, padded_len);
    free(cipher);
    if (b64) *out_len = strlen(b64);
    return b64;
}

static char *aes_cbc_decrypt_b64(const uint8_t *in, size_t len, size_t *out_len) {
    size_t clen = 0;
    uint8_t *cipher = base64_decode((const char *)in, len, &clen);
    if (!cipher) return NULL;
    if (clen == 0) {
        free(cipher);
        char *empty = (char *)malloc(1);
        if (!empty) return NULL;
        empty[0] = '\0';
        *out_len = 0;
        return empty;
    }
    size_t padded_len = ((clen + 15) / 16) * 16;
    uint8_t *padded = (uint8_t *)calloc(padded_len, 1);
    if (!padded) { free(cipher); return NULL; }
    memcpy(padded, cipher, clen);
    uint8_t *plain = (uint8_t *)malloc(padded_len + 1);
    if (!plain) { free(cipher); free(padded); return NULL; }
    uint8_t rk[240];
    key_expand_256(rk, fixed_key);
    uint8_t prev[16];
    memcpy(prev, fixed_iv, 16);
    for (size_t off = 0; off < padded_len; off += 16) {
        uint8_t dec[16];
        aes_decrypt_block(padded + off, dec, rk);
        for (int i = 0; i < 16; i++) plain[off + i] = (uint8_t)(dec[i] ^ prev[i]);
        memcpy(prev, padded + off, 16);
    }
    free(cipher);
    free(padded);
    /* The original builds a C string, so an embedded/trailing NUL terminates it. */
    size_t n = 0;
    while (n < padded_len && plain[n] != 0) n++;
    plain[n] = '\0';
    *out_len = n;
    return (char *)plain;
}

#ifdef AES_TEST
#include <stdio.h>
int main(void) {
    const char *tests[] = {
        "hello", "0123456789abcdef", "\xe4\xb8\xad\xe6\x96\x87\xe6\xb5\x8b\xe8\xaf\x95",
        "", "Hikvision-IP-Test-123"
    };
    for (int i = 0; i < 5; i++) {
        size_t n = strlen(tests[i]);
        size_t elen = 0;
        char *enc = aes_cbc_encrypt_b64((const uint8_t *)tests[i], n, &elen);
        size_t dlen = 0;
        char *dec = aes_cbc_decrypt_b64((const uint8_t *)enc, elen, &dlen);
        printf("%d:%s|%s|%s\n", i, tests[i], enc ? enc : "(null)", dec ? dec : "(null)");
        free(enc); free(dec);
    }
    return 0;
}
#endif

/* ---- JNI entry points ---- */
#ifndef AES_FREESTANDING

JNIEXPORT jstring JNICALL
Java_com_hik_mobileutility_MobileUtility_AES_1CBC_1Encrypt(JNIEnv *env, jobject thiz, jstring plain, jstring key) {
    (void)thiz; (void)key;
    const char *in = (*env)->GetStringUTFChars(env, plain, NULL);
    if (!in) return NULL;
    size_t out_len = 0;
    char *out = aes_cbc_encrypt_b64((const uint8_t *)in, strlen(in), &out_len);
    (*env)->ReleaseStringUTFChars(env, plain, in);
    if (!out) return NULL;
    jstring ret = (*env)->NewStringUTF(env, out);
    free(out);
    return ret;
}

JNIEXPORT jstring JNICALL
Java_com_hik_mobileutility_MobileUtility_AES_1CBC_1Decrypt(JNIEnv *env, jobject thiz, jstring cipher, jstring key) {
    (void)thiz; (void)key;
    const char *in = (*env)->GetStringUTFChars(env, cipher, NULL);
    if (!in) return NULL;
    size_t out_len = 0;
    char *out = aes_cbc_decrypt_b64((const uint8_t *)in, strlen(in), &out_len);
    (*env)->ReleaseStringUTFChars(env, cipher, in);
    if (!out) return NULL;
    jstring ret = (*env)->NewStringUTF(env, out);
    free(out);
    return ret;
}

JNIEXPORT jbyteArray JNICALL
Java_com_hik_mobileutility_MobileUtility_AES_1ECB_1Encrypt(JNIEnv *env, jobject thiz, jbyteArray data, jint len, jbyteArray key, jint keyLen) {
    (void)thiz; (void)data; (void)len; (void)key; (void)keyLen; (void)env;
    return NULL;
}

JNIEXPORT jbyteArray JNICALL
Java_com_hik_mobileutility_MobileUtility_AES_1ECB_1Decrypt(JNIEnv *env, jobject thiz, jbyteArray data, jint len, jbyteArray key, jint keyLen) {
    (void)thiz; (void)data; (void)len; (void)key; (void)keyLen; (void)env;
    return NULL;
}

JNIEXPORT jobject JNICALL
Java_com_hik_mobileutility_MobileUtility_RSA_1GenerateKeyPair(JNIEnv *env, jobject thiz) {
    (void)env; (void)thiz; return NULL;
}

JNIEXPORT jbyteArray JNICALL
Java_com_hik_mobileutility_MobileUtility_RSA_1EncryptByPublicKey(JNIEnv *env, jobject thiz, jobject pair, jbyteArray data, jint len) {
    (void)env; (void)thiz; (void)pair; (void)data; (void)len; return NULL;
}

JNIEXPORT jbyteArray JNICALL
Java_com_hik_mobileutility_MobileUtility_RSA_1DecryptByPrivateKey(JNIEnv *env, jobject thiz, jobject pair, jbyteArray data, jint len) {
    (void)env; (void)thiz; (void)pair; (void)data; (void)len; return NULL;
}

JNIEXPORT jint JNICALL
Java_com_hik_mobileutility_MobileUtility_checkPasswordLevel(JNIEnv *env, jobject thiz, jstring password, jstring account) {
    (void)env; (void)thiz; (void)password; (void)account;
    return 0;
}

JNIEXPORT jobjectArray JNICALL
Java_com_hik_mobileutility_MobileUtility_getDeviceList(JNIEnv *env, jobject thiz, jstring qr) {
    (void)env; (void)thiz; (void)qr;
    return NULL;
}

JNIEXPORT jstring JNICALL
Java_com_hik_mobileutility_MobileUtility_getDeviceQRString(JNIEnv *env, jobject thiz, jobjectArray devices) {
    (void)thiz; (void)devices;
    return (*env)->NewStringUTF(env, "");
}

JNIEXPORT jobjectArray JNICALL
Java_com_hik_mobileutility_MobileUtility_getFireInfo(JNIEnv *env, jobject thiz, jbyteArray data, jint len) {
    (void)env; (void)thiz; (void)data; (void)len;
    return NULL;
}

JNIEXPORT jobjectArray JNICALL
Java_com_hik_mobileutility_MobileUtility_getHeatInfo(JNIEnv *env, jobject thiz, jbyteArray data, jint len) {
    (void)env; (void)thiz; (void)data; (void)len;
    return NULL;
}

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *reserved) {
    (void)vm; (void)reserved;
    return JNI_VERSION_1_6;
}
#endif /* AES_FREESTANDING */
