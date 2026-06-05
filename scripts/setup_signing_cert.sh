#!/usr/bin/env bash
# Create a stable self-signed code-signing identity for Lumen.
#
# Why: macOS ties Screen Recording (and other TCC) grants to a binary's code
# signature. Ad-hoc signing ("codesign --sign -") produces a Designated
# Requirement based on the binary's cdhash, which changes on every rebuild — so
# the permission is lost each time and the system prompt is unreliable for a
# bare CLI binary. Signing with a stable self-signed cert gives sunshine a
# constant identity, so you grant Screen Recording once and it survives rebuilds.
#
# Idempotent: re-running detects an existing identity and does nothing.
set -euo pipefail

CERT_CN="Lumen Code Signing"
KEYCHAIN="$HOME/Library/Keychains/login.keychain-db"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

if security find-identity -v -p codesigning 2>/dev/null | grep -q "$CERT_CN"; then
    echo "[OK] Code-signing identity '$CERT_CN' already exists."
    exit 0
fi

echo "[INFO] Creating self-signed code-signing identity '$CERT_CN'..."

# Self-signed leaf with the codeSigning EKU — the minimum codesign needs.
openssl req -x509 -newkey rsa:2048 -nodes \
    -keyout "$WORK/key.pem" \
    -out "$WORK/cert.pem" \
    -days 7300 \
    -subj "/CN=$CERT_CN" \
    -addext "keyUsage=critical,digitalSignature" \
    -addext "extendedKeyUsage=critical,codeSigning" \
    -addext "basicConstraints=critical,CA:false" 2>/dev/null

openssl pkcs12 -export \
    -out "$WORK/bundle.p12" \
    -inkey "$WORK/key.pem" \
    -in "$WORK/cert.pem" \
    -passout pass:lumen 2>/dev/null

# Import key + cert; -A lets codesign use the key without a per-use prompt.
security import "$WORK/bundle.p12" -k "$KEYCHAIN" -P lumen -T /usr/bin/codesign -A

# Trust it for code signing in the user domain so it is a *valid* identity
# (find-identity -v). This may pop a one-time authorization dialog.
security add-trusted-cert -r trustRoot -p codeSign -k "$KEYCHAIN" "$WORK/cert.pem" 2>/dev/null || \
    echo "[WARN] Could not set trust automatically — if signing fails, trust '$CERT_CN' for Code Signing in Keychain Access."

if security find-identity -v -p codesigning 2>/dev/null | grep -q "$CERT_CN"; then
    echo "[OK] Identity '$CERT_CN' created and ready."
else
    echo "[WARN] Identity created but not yet listed as valid; codesign may still work. Verify with: security find-identity -v -p codesigning"
fi
