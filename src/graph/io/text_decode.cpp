/**
 * @file text_decode.cpp
 * @brief Implements decodeText() and availableTextEncodings(). Constraint: no widgets.
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 */

#include "text_decode.h"

#include <QMap>
#include <QRegularExpression>
#include <QTextCodec>

namespace SocNetV::IO
{

QString decodeText(const QByteArray &rawData, const QString &codecName, bool *known)
{
    QTextCodec *codec = codecName.isEmpty() ? nullptr : QTextCodec::codecForName(codecName.toLatin1());
    if (known)
        *known = codec != nullptr;
    if (!codec)
        codec = QTextCodec::codecForName("UTF-8");
    return codec->toUnicode(rawData);
}

bool isKnownTextEncoding(const QString &codecName)
{
    return !codecName.isEmpty() && QTextCodec::codecForName(codecName.toLatin1()) != nullptr;
}

QStringList availableTextEncodings()
{
    static const QRegularExpression iso8859(QStringLiteral("ISO[- ]8859-([0-9]+).*"));
    QMap<QString, QString> sorted;
    const QList<int> mibs = QTextCodec::availableMibs();
    for (int mib : mibs)
    {
        const QTextCodec *codec = QTextCodec::codecForMib(mib);
        if (!codec)
            continue;
        const QString name = QString::fromLatin1(codec->name());
        QString key = name.toUpper();
        const QRegularExpressionMatch match = iso8859.match(key);
        int rank = 5;
        if (key.startsWith(QLatin1String("UTF-8")))
            rank = 1;
        else if (key.startsWith(QLatin1String("UTF-16")))
            rank = 2;
        else if (match.hasMatch())
            rank = match.captured(1).size() == 1 ? 3 : 4;
        sorted.insert(QString(QChar(u'0' + rank)) + key, name);
    }
    return sorted.values();
}

} // namespace SocNetV::IO
