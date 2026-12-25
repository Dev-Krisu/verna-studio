/*
    SPDX-FileCopyrightText: 2017 Nicolas Carion
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "definitions.h"
#include <QHash>
#include <QSet>
#include <memory>
#include <mlt++/Mlt.h>
#include <mutex>
#include <unordered_map>

/** @class AbstractAssetsRepository
    @brief This class is the base class for assets (transitions or effets) repositories
 */
template <typename AssetType> class AbstractAssetsRepository
{

public:
    AbstractAssetsRepository();
    virtual ~AbstractAssetsRepository() = default;

    /** @brief Returns true if a given asset exists
     */
    bool exists(const QString &assetId) const;

    /** @brief Returns a vector of pair (asset id, asset name)
     */
    QVector<QPair<QString, QString>> getNames() const;
    QVector<QPair<QString, QString>> getNamesByType(bool isAudio) const;

    /** @brief Return type of asset */
    AssetType getType(const QString &assetId) const;
    bool isIncludedInList(const QString &assetId) const;

    void getAttributes(const QString &assetId, bool *isPreferred, bool *isIncluded, bool *supportsTenBit);

    /** @brief Return type of asset */
    bool isUnique(const QString &assetId) const;

    /** @brief Return name of asset */
    Q_INVOKABLE QString getName(const QString &assetId) const;

    /** @brief Return description of asset */
    QString getDescription(const QString &assetId) const;
    /** @brief Return version of asset */
    int getVersion(const QString &assetId) const;

    /** @brief Returns a DomElement representing the asset's properties */
    QDomElement getXml(const QString &assetId);

protected:
    struct Info
    {
        QString id;    // identifier of the asset
        QString mltId; //"tag" of the asset, that is the name of the mlt service
        QString name, description, author, version_str;
        int version{};
        bool included{false};
        QMap<QString, QVariant> features;
        QDomElement xml;
        // Path of the custom xml file this asset was loaded from (empty for
        // assets built purely from MLT metadata). The xml element of file-based
        // assets is not retained after startup (there are hundreds of them and
        // most are never used in a session); getXml() transparently reloads it
        // from this file on first use.
        QString xmlFile;
        bool isGroupAsset{false}; // asset is an effect group
        bool uniqueAsset{false};  // asset xml carries the "unique" attribute
        bool internal{false};     // not in the lists of assets, asset xml carries the "internal" attribute
        QString dependency;       // "dependency" attribute of the custom xml, if any
        QStringList groupEffects; // ids of the effects used by an effect group
        AssetType type;
    };

    // Reads the asset list from file and populates appropriate structure
    void parseAssetList(const QStringList &filePaths, QSet<QString> &destination);

    /** @brief Lazily (re)load the xml of a file-based asset from its source file if it
        was not kept in memory. Non-const, fills the stored Info.
     */
    void ensureXmlLoaded(typename std::unordered_map<QString, Info>::iterator itr);

    void init();
    virtual Mlt::Properties *retrieveListFromMlt() const = 0;

    /** @brief Parse some info from a mlt structure
       @param res Datastructure to fill
       @return true on success
    */
    bool parseInfoFromMlt(const QString &assetId, Info &res);

    /** @brief Returns the metadata associated with the given asset*/
    virtual Mlt::Properties *getMetadata(const QString &assetId) const = 0;

    /** @brief Parse one asset from its XML content
       @param res data structure to fill
       @return true of success
     */
    bool parseInfoFromXml(const QDomElement &assetXml, Info &res) const;

    /** @brief Define default features for assets
       @param res data structure to fill
     */
    void setDefaultFeatures(Info &res) const;

    /** @brief Figure what is the type of the asset based on its metadata and store it in res*/
    virtual void parseType(Mlt::Properties *metadata, Info &res) = 0;

    /** @brief Parses one custom asset file and returns the parsed assets.
        Safe to call concurrently: it only reads the (already populated) m_assets
        map and the filesystem. Implementations that query MLT metadata must
        serialize those calls (see EffectsRepository::parseCustomAssetFile).
        The returned Info structs carry their xml element and xmlFile path.
     */
    virtual std::unordered_map<QString, Info> parseCustomAssetFile(const QString &file_name) const = 0;

    /** @brief Decides if an asset parsed from a custom file should be added to the
        assets collected from the previously processed files. Checks that depend on other
        files must be done here, since parseCustomAssetFile only knows about its own file.
     */
    virtual bool acceptCustomAsset(const Info &asset, const std::unordered_map<QString, Info> &collectedAssets) const
    {
        Q_UNUSED(asset)
        Q_UNUSED(collectedAssets)
        return true;
    }

    /** @brief Returns the path to custom XML description of the assets*/
    virtual QStringList assetDirs() const = 0;

    /** @brief Returns the path to the asset list that are used internally
     *  by MLT but should be hidden like avfilter.swscale */
    virtual QStringList assetHiddenPath() const = 0;

    /** @brief Returns the path to the asset list that will be displayed*/
    virtual QStringList assetIncludedPath() const = 0;

    /** @brief Returns the path to the asset list that will be hidden*/
    virtual QStringList assetExcludedPath() const = 0;

    /** @brief Returns the path to the assets' preferred list*/
    virtual QString assetPreferredListPath() const = 0;

    QStringList qtDataDir(const QString &assetLocation) const;

    std::unordered_map<QString, Info> m_assets;

    /** @brief Names of all MLT filters and transitions, cached at init() so that
        dependency and availability checks don't rescan the MLT lists each time */
    QSet<QString> m_mltAssetNames;

    /** @brief Versions of the installed MLT services with valid metadata, cached at init().
        Custom assets replace the MLT entries in m_assets, so this is needed to select the
        matching version when a custom xml file is parsed again after startup */
    QHash<QString, int> m_mltAssetVersions;

    QSet<QString> m_hiddenList;
    QSet<QString> m_excludedList;
    QSet<QString> m_includedList;

    QSet<QString> m_preferred_list;
};

#include "abstractassetsrepository.ipp"
