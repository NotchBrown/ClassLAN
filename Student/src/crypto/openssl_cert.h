#pragma once

#include <QString>

bool generate_self_signed_cert_lib(const QString &certPath,
                                   const QString &keyPath,
                                   int keyLength,
                                   int days,
                                   const QString &commonName);
