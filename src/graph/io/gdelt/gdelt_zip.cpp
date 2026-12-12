/**
 * @file gdelt_zip.cpp
 * @brief Implements GdeltZip::extractDataFile() on top of miniz's zip reader (WS20).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "gdelt_zip.h"

#include <miniz.h>

#include <cstring>

namespace GdeltZip {

namespace {

// Owns an mz_zip_archive opened for reading and closes it on every exit path.
class ArchiveReader
{
public:
    ArchiveReader() { mz_zip_zero_struct(&m_zip); }
    ~ArchiveReader()
    {
        if (m_open)
            mz_zip_reader_end(&m_zip);
    }
    ArchiveReader(const ArchiveReader &) = delete;
    ArchiveReader &operator=(const ArchiveReader &) = delete;

    bool open(const QByteArray &bytes)
    {
        m_open = mz_zip_reader_init_mem(&m_zip, bytes.constData(),
                                        static_cast<size_t>(bytes.size()), 0);
        return m_open;
    }
    mz_zip_archive *get() { return &m_zip; }

private:
    mz_zip_archive m_zip;
    bool m_open = false;
};

Result fail(Status status, const QString &message)
{
    Result r;
    r.status = status;
    r.errorString = message;
    return r;
}

} // namespace

Result extractDataFile(const QByteArray &zipBytes, qint64 maxUncompressedBytes)
{
    if (maxUncompressedBytes < 0)
        maxUncompressedBytes = 0;

    if (zipBytes.isEmpty())
        return fail(Status::NotAnArchive, QStringLiteral("Empty input"));

    ArchiveReader reader;
    if (!reader.open(zipBytes))
        return fail(Status::NotAnArchive,
                    QStringLiteral("Not a readable zip archive: %1")
                        .arg(QString::fromUtf8(mz_zip_get_error_string(mz_zip_get_last_error(reader.get())))));

    mz_zip_archive *zip = reader.get();

    if (mz_zip_reader_get_num_files(zip) != 1)
        return fail(Status::UnexpectedLayout,
                    QStringLiteral("Archive must contain exactly one entry, found %1")
                        .arg(mz_zip_reader_get_num_files(zip)));

    mz_zip_archive_file_stat st;
    std::memset(&st, 0, sizeof(st));
    if (!mz_zip_reader_file_stat(zip, 0, &st))
        return fail(Status::Corrupt, QStringLiteral("Cannot read the archive entry's header"));

    if (st.m_is_directory)
        return fail(Status::UnexpectedLayout, QStringLiteral("The archive entry is a directory"));

    if (st.m_is_encrypted || !st.m_is_supported)
        return fail(Status::Unsupported,
                    QStringLiteral("The archive entry is encrypted or uses an unsupported compression method"));

    // Size cap first: nothing is allocated for an entry that declares more than we accept.
    if (st.m_uncomp_size > static_cast<mz_uint64>(maxUncompressedBytes))
        return fail(Status::TooLarge,
                    QStringLiteral("Entry declares %1 bytes uncompressed, limit is %2")
                        .arg(st.m_uncomp_size)
                        .arg(maxUncompressedBytes));

    Result r;
    r.entryName = QString::fromUtf8(st.m_filename);
    r.data = QByteArray(static_cast<qsizetype>(st.m_uncomp_size), Qt::Uninitialized);

    // Verifies the stored CRC-32 and that exactly m_uncomp_size bytes were produced.
    if (!mz_zip_reader_extract_to_mem(zip, 0, r.data.data(),
                                      static_cast<size_t>(st.m_uncomp_size), 0))
    {
        const mz_zip_error err = mz_zip_get_last_error(zip);
        const QString msg = QString::fromUtf8(mz_zip_get_error_string(err));
        Result f = fail(err == MZ_ZIP_CRC_CHECK_FAILED ? Status::CrcMismatch : Status::Corrupt,
                        QStringLiteral("Extraction failed: %1").arg(msg));
        f.entryName = r.entryName;
        return f;
    }

    r.status = Status::Ok;
    return r;
}

} // namespace GdeltZip
