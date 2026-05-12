#include "crypto/openssl_cert.h"

#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>
#include <QByteArray>
#include <QHostAddress>

bool generate_self_signed_cert_lib(const QString &certPath,
                                   const QString &keyPath,
                                   int keyLength,
                                   int days,
                                   const QString &commonName)
{
  bool ok = false;
  EVP_PKEY *pkey = nullptr;
  EVP_PKEY_CTX *pctx = nullptr;
  X509 *x509 = nullptr;
  BIO *bio = nullptr;

  QByteArray certPathBA = certPath.toLocal8Bit();
  QByteArray keyPathBA = keyPath.toLocal8Bit();
  const char *certFile = certPathBA.constData();
  const char *keyFile = keyPathBA.constData();

  do {
    pctx = EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, nullptr);
    if (!pctx) break;
    if (EVP_PKEY_keygen_init(pctx) <= 0) break;
    if (EVP_PKEY_CTX_set_rsa_keygen_bits(pctx, keyLength) <= 0) break;
    if (EVP_PKEY_keygen(pctx, &pkey) <= 0) break;
    EVP_PKEY_CTX_free(pctx);
    pctx = nullptr;

    x509 = X509_new();
    if (!x509) break;

    ASN1_INTEGER_set(X509_get_serialNumber(x509), 1);
    X509_gmtime_adj(X509_get_notBefore(x509), 0);
    X509_gmtime_adj(X509_get_notAfter(x509), (long)60*60*24*days);
    if (!X509_set_pubkey(x509, pkey)) break;

    X509_NAME *name = X509_get_subject_name(x509);
    QByteArray cn = commonName.toUtf8();
    if (!X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_UTF8,
                                    reinterpret_cast<const unsigned char*>(cn.constData()), -1, -1, 0)) break;
    X509_set_issuer_name(x509, name);

    // Add Subject Alternative Name (SAN) so hostname/IP verification succeeds.
    {
      X509V3_CTX ctx;
      X509V3_set_ctx_nodb(&ctx);
      X509V3_set_ctx(&ctx, x509, x509, nullptr, nullptr, 0);

      QString sanQt;
      QString cnTrim = commonName.trimmed();
      if (!cnTrim.isEmpty()) {
        QHostAddress ha(cnTrim);
        if (!ha.isNull()) {
          sanQt += QString("IP:%1,").arg(cnTrim);
        } else {
          sanQt += QString("DNS:%1,").arg(cnTrim);
        }
      }
      // Always include localhost and loopback IP for local testing
      sanQt += "DNS:localhost,IP:127.0.0.1";

      QByteArray sanBa = sanQt.toUtf8();
      X509_EXTENSION *ext = X509V3_EXT_conf_nid(nullptr, &ctx, NID_subject_alt_name, sanBa.constData());
      if (ext) {
        X509_add_ext(x509, ext, -1);
        X509_EXTENSION_free(ext);
      }
    }

    // Add X509v3 extensions so this self-signed certificate can act as a root CA
    {
      X509V3_CTX extctx;
      X509V3_set_ctx_nodb(&extctx);
      X509V3_set_ctx(&extctx, x509, x509, nullptr, nullptr, 0);

      X509_EXTENSION *e = nullptr;
      e = X509V3_EXT_conf_nid(nullptr, &extctx, NID_basic_constraints, "CA:TRUE");
      if (e) { X509_add_ext(x509, e, -1); X509_EXTENSION_free(e); }

      e = X509V3_EXT_conf_nid(nullptr, &extctx, NID_key_usage, "keyCertSign,cRLSign,digitalSignature");
      if (e) { X509_add_ext(x509, e, -1); X509_EXTENSION_free(e); }

      e = X509V3_EXT_conf_nid(nullptr, &extctx, NID_subject_key_identifier, "hash");
      if (e) { X509_add_ext(x509, e, -1); X509_EXTENSION_free(e); }

      e = X509V3_EXT_conf_nid(nullptr, &extctx, NID_authority_key_identifier, "keyid,issuer");
      if (e) { X509_add_ext(x509, e, -1); X509_EXTENSION_free(e); }
    }

    if (!X509_sign(x509, pkey, EVP_sha256())) break;

    bio = BIO_new_file(certFile, "w");
    if (!bio) break;
    if (!PEM_write_bio_X509(bio, x509)) break;
    BIO_free(bio); bio = nullptr;

    bio = BIO_new_file(keyFile, "w");
    if (!bio) break;
    if (!PEM_write_bio_PrivateKey(bio, pkey, nullptr, nullptr, 0, nullptr, nullptr)) break;
    BIO_free(bio); bio = nullptr;

    ok = true;
  } while(false);

  if (bio) BIO_free(bio);
  if (x509) X509_free(x509);
  if (pkey) EVP_PKEY_free(pkey);
  if (pctx) EVP_PKEY_CTX_free(pctx);
  return ok;
}
