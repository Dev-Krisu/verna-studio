# SPDX-FileCopyrightText: Pino Toscano  <pino@kde.org>
# SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

function get_files
{
    echo org.verna.VernaStudio.xml
}

function po_for_file
{
    case "$1" in
       org.verna.VernaStudio.xml)
           echo kdenlive_xml_mimetypes.po
       ;;
    esac
}

function tags_for_file
{
    case "$1" in
       org.verna.VernaStudio.xml)
           echo comment
       ;;
    esac
}
