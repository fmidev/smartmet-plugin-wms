#include "PrecontourDiskStore.h"
#include <boost/regex.hpp>
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <sys/statvfs.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <ogr_geometry.h>
#include <sstream>
#include <thread>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{
const char* const Magic = "PCW1";
const char* const VersionFile = "VERSION";

const boost::regex model_dir_pattern("^[0-9a-f]{16}$");
const boost::regex file_pattern("^([0-9a-f]{16})(-f)?\\.wkb$");
const boost::regex tmp_pattern("^[0-9a-f]{16}(-f)?\\.wkb\\.[0-9a-f]+\\.tmp$");

std::size_t parse_hex(const std::string& theText)
{
  return std::stoull(theText, nullptr, 16);
}

std::time_t file_time(const std::filesystem::path& thePath)
{
  // file_time_type has no portable conversion in C++17, use the difference to now
  const auto ftime = std::filesystem::last_write_time(thePath);
  const auto age = std::filesystem::file_time_type::clock::now() - ftime;
  return std::time(nullptr) - std::chrono::duration_cast<std::chrono::seconds>(age).count();
}

void append_u32(std::string& theOut, std::uint32_t theValue)
{
  char buffer[4];
  std::memcpy(buffer, &theValue, 4);
  theOut.append(buffer, 4);
}

std::uint32_t read_u32(const std::string& theData, std::size_t& thePos)
{
  if (thePos + 4 > theData.size())
    throw Fmi::Exception(BCP, "Truncated precontour file");
  std::uint32_t value = 0;
  std::memcpy(&value, theData.data() + thePos, 4);
  thePos += 4;
  return value;
}

bool read_file(const std::string& theFile, std::string& theData)
{
  std::ifstream in(theFile, std::ios::binary);
  if (!in)
    return false;
  std::ostringstream buffer;
  buffer << in.rdbuf();
  theData = buffer.str();
  return !in.bad();
}

}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief File format: magic, geometry count, then the WKB size and data of
 *        each geometry, size 0 for an empty result. Little endian.
 */
// ----------------------------------------------------------------------

std::string PrecontourDiskStore::serialize(const PrecontourStore::Geometries& theGeometries)
{
  try
  {
    std::string out(Magic);
    append_u32(out, static_cast<std::uint32_t>(theGeometries.size()));
    std::vector<unsigned char> wkb;
    for (const auto& geom : theGeometries)
    {
      if (!geom)
      {
        append_u32(out, 0);
        continue;
      }
      const auto n = geom->WkbSize();
      wkb.resize(n);
      if (geom->exportToWkb(wkbNDR, wkb.data(), wkbVariantIso) != OGRERR_NONE)
        throw Fmi::Exception(BCP, "Failed to export a contour to WKB");
      append_u32(out, static_cast<std::uint32_t>(n));
      out.append(reinterpret_cast<const char*>(wkb.data()), n);
    }
    return out;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to serialize precontoured geometries");
  }
}

PrecontourStore::Geometries PrecontourDiskStore::deserialize(const std::string& theData)
{
  try
  {
    if (theData.compare(0, 4, Magic) != 0)
      throw Fmi::Exception(BCP, "Not a precontour file");
    std::size_t pos = 4;
    const auto count = read_u32(theData, pos);
    if (count > theData.size())
      throw Fmi::Exception(BCP, "Invalid geometry count in a precontour file");

    PrecontourStore::Geometries ret;
    ret.reserve(count);
    for (std::uint32_t i = 0; i < count; i++)
    {
      const auto n = read_u32(theData, pos);
      if (n == 0)
      {
        ret.emplace_back();
        continue;
      }
      if (pos + n > theData.size())
        throw Fmi::Exception(BCP, "Truncated precontour file");
      OGRGeometry* geom = nullptr;
      const auto* wkb = reinterpret_cast<const unsigned char*>(theData.data() + pos);
      if (OGRGeometryFactory::createFromWkb(wkb, nullptr, &geom, n, wkbVariantIso) != OGRERR_NONE ||
          geom == nullptr)
        throw Fmi::Exception(BCP, "Invalid WKB in a precontour file");
      ret.emplace_back(geom);
      pos += n;
    }
    if (pos != theData.size())
      throw Fmi::Exception(BCP, "Trailing data in a precontour file");
    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to deserialize precontoured geometries");
  }
}

PrecontourDiskStore::PrecontourDiskStore(Settings theSettings, std::string theVersion)
    : itsSettings(std::move(theSettings)), itsVersion(std::move(theVersion))
{
}

std::string PrecontourDiskStore::modelDir(std::size_t theModelHash) const
{
  return fmt::format("{}/{:016x}", itsSettings.path, theModelHash);
}

std::string PrecontourDiskStore::fileName(std::size_t theModelHash,
                                          std::size_t theKey,
                                          bool theForced) const
{
  return fmt::format("{}/{:016x}{}.wkb", modelDir(theModelHash), theKey, theForced ? "-f" : "");
}

// ----------------------------------------------------------------------
/*!
 * \brief Scan the directory and rebuild the index
 */
// ----------------------------------------------------------------------

void PrecontourDiskStore::open()
{
  try
  {
    namespace fs = std::filesystem;
    const fs::path root(itsSettings.path);
    fs::create_directories(root);

    // Read the version of the files

    std::string version;
    const auto version_file = (root / VersionFile).string();
    if (read_file(version_file, version))
      while (!version.empty() && version.back() == '\n')
        version.pop_back();
    const bool reuse = (version == itsVersion);

    std::unordered_map<std::size_t, FileInfo> files;
    std::map<std::size_t, std::set<std::size_t>> model_keys;
    std::size_t total = 0;
    std::size_t deleted_files = 0;
    std::size_t deleted_bytes = 0;

    for (const auto& dir : fs::directory_iterator(root))
    {
      const auto dirname = dir.path().filename().string();
      if (!dir.is_directory() || !boost::regex_match(dirname, model_dir_pattern))
        continue;
      const auto model = parse_hex(dirname);

      for (const auto& file : fs::directory_iterator(dir.path()))
      {
        const auto name = file.path().filename().string();
        boost::smatch match;
        if (reuse && file.is_regular_file() && boost::regex_match(name, match, file_pattern))
        {
          FileInfo info;
          info.model = model;
          info.bytes = file.file_size();
          info.created = file_time(file.path());
          info.accessed = static_cast<std::uint64_t>(info.created) * 1000000;
          info.forced = match[2].matched;
          const auto key = parse_hex(match[1]);
          files[key] = info;
          model_keys[model].insert(key);
          total += info.bytes;
        }
        else if (boost::regex_match(name, file_pattern) || boost::regex_match(name, tmp_pattern))
        {
          std::error_code ec;
          const auto size = file.file_size(ec);
          if (fs::remove(file.path(), ec))
          {
            ++deleted_files;
            deleted_bytes += (ec ? 0 : size);
          }
        }
      }

      if (model_keys.find(model) == model_keys.end())
      {
        std::error_code ec;
        fs::remove(dir.path(), ec);  // fails if foreign files remain
      }
    }

    if (!reuse)
    {
      const auto tmp = version_file + ".tmp";
      {
        std::ofstream out(tmp);
        out << itsVersion << '\n';
        if (!out)
          throw Fmi::Exception(BCP, "Failed to write the precontour store version")
              .addParameter("File", tmp);
      }
      fs::rename(tmp, version_file);
    }

    {
      std::scoped_lock lock(itsMutex);
      itsFiles = std::move(files);
      itsModelKeys = std::move(model_keys);
      itsBytes = total;
      itsOpenTime = std::time(nullptr);
      itsSequence = static_cast<std::uint64_t>(itsOpenTime + 1) * 1000000;
      itsCounters.reused_files = itsFiles.size();
      itsCounters.deleted_files += deleted_files;
      itsCounters.deleted_bytes += deleted_bytes;
    }

    checkFreeSpace();
    itsOpen = true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to open the precontour disk store")
        .addParameter("Path", itsSettings.path);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Read the contours of a key
 */
// ----------------------------------------------------------------------

PrecontourStore::GeometriesPtr PrecontourDiskStore::find(std::size_t theModelHash,
                                                         std::size_t theKey)
{
  if (!itsOpen)
    return {};

  bool forced = false;
  {
    std::scoped_lock lock(itsMutex);
    auto pos = itsFiles.find(theKey);
    if (pos == itsFiles.end() || pos->second.model != theModelHash)
    {
      ++itsCounters.misses;
      return {};
    }
    pos->second.accessed = ++itsSequence;
    forced = pos->second.forced;
  }

  try
  {
    std::string data;
    if (!read_file(fileName(theModelHash, theKey, forced), data))
      throw Fmi::Exception(BCP, "Failed to read a precontour file");
    auto geoms = std::make_shared<PrecontourStore::Geometries>(deserialize(data));
    std::scoped_lock lock(itsMutex);
    ++itsCounters.hits;
    return geoms;
  }
  catch (...)
  {
    // Possibly deleted by a sweep in between, or corrupted
    deleteFiles({theKey});
    std::scoped_lock lock(itsMutex);
    ++itsCounters.read_failures;
    ++itsCounters.misses;
    return {};
  }
}

bool PrecontourDiskStore::contains(std::size_t theKey) const
{
  if (!itsOpen)
    return false;
  std::scoped_lock lock(itsMutex);
  return itsFiles.find(theKey) != itsFiles.end();
}

// ----------------------------------------------------------------------
/*!
 * \brief Write the contours of a key into a temporary file and rename it
 */
// ----------------------------------------------------------------------

bool PrecontourDiskStore::write(std::size_t theModelHash,
                                std::size_t theKey,
                                const PrecontourStore::Geometries& theGeometries,
                                bool theForced)
{
  if (!itsOpen || !itsWritable)
    return false;

  namespace fs = std::filesystem;
  const auto file = fileName(theModelHash, theKey, theForced);
  const auto tmp =
      fmt::format("{}.{:x}.tmp", file, std::hash<std::thread::id>()(std::this_thread::get_id()));
  try
  {
    const auto data = serialize(theGeometries);
    fs::create_directories(modelDir(theModelHash));
    {
      std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
      out.write(data.data(), static_cast<std::streamsize>(data.size()));
      out.close();
      if (!out)
        throw Fmi::Exception(BCP, "Failed to write a precontour file");
    }
    fs::rename(tmp, file);

    std::scoped_lock lock(itsMutex);
    auto& info = itsFiles[theKey];
    itsBytes -= info.bytes;  // zero unless rewritten
    info.model = theModelHash;
    info.bytes = data.size();
    info.created = std::time(nullptr);
    info.accessed = ++itsSequence;
    info.forced = theForced;
    itsModelKeys[theModelHash].insert(theKey);
    itsBytes += info.bytes;
    ++itsCounters.writes;
    return true;
  }
  catch (...)
  {
    std::error_code ec;
    fs::remove(tmp, ec);
    std::scoped_lock lock(itsMutex);
    if (itsCounters.write_failures++ == 0)
      Fmi::Exception::Trace(BCP, "Failed to write to the precontour disk store").printError();
    return false;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Delete the given files and update the index
 */
// ----------------------------------------------------------------------

void PrecontourDiskStore::deleteFiles(const std::vector<std::size_t>& theKeys)
{
  std::vector<std::pair<std::string, std::size_t>> files;
  std::set<std::size_t> models;
  {
    std::scoped_lock lock(itsMutex);
    for (auto key : theKeys)
    {
      auto pos = itsFiles.find(key);
      if (pos == itsFiles.end())
        continue;
      const auto& info = pos->second;
      files.emplace_back(fileName(info.model, key, info.forced), info.bytes);
      itsBytes -= info.bytes;
      auto mpos = itsModelKeys.find(info.model);
      if (mpos != itsModelKeys.end())
      {
        mpos->second.erase(key);
        if (mpos->second.empty())
        {
          models.insert(info.model);
          itsModelKeys.erase(mpos);
        }
      }
      itsFiles.erase(pos);
    }
  }

  std::size_t deleted = 0;
  std::size_t bytes = 0;
  for (const auto& file : files)
  {
    std::error_code ec;
    if (std::filesystem::remove(file.first, ec))
    {
      ++deleted;
      bytes += file.second;
    }
  }
  for (auto model : models)
  {
    std::error_code ec;
    std::filesystem::remove(modelDir(model), ec);  // fails if not empty
  }

  std::scoped_lock lock(itsMutex);
  itsCounters.deleted_files += deleted;
  itsCounters.deleted_bytes += bytes;
}

void PrecontourDiskStore::removeModel(std::size_t theModelHash)
{
  if (!itsOpen)
    return;
  std::vector<std::size_t> keys;
  {
    std::scoped_lock lock(itsMutex);
    auto pos = itsModelKeys.find(theModelHash);
    if (pos == itsModelKeys.end())
      return;
    keys.assign(pos->second.begin(), pos->second.end());
  }
  deleteFiles(keys);
}

// ----------------------------------------------------------------------
/*!
 * \brief Delete files no longer needed and check the free space
 */
// ----------------------------------------------------------------------

void PrecontourDiskStore::sweep(const std::optional<std::set<std::size_t>>& theLiveModels)
{
  if (!itsOpen)
    return;

  try
  {
    const auto now = std::time(nullptr);
    std::vector<std::size_t> expired;
    std::vector<std::pair<std::size_t, const FileInfo*>> candidates;

    {
      std::scoped_lock lock(itsMutex);
      const bool check_live =
          (theLiveModels && now - itsOpenTime >= static_cast<std::time_t>(itsSettings.grace));
      std::size_t remaining = itsBytes;

      for (const auto& item : itsFiles)
      {
        const auto& info = item.second;
        if (now - info.created > static_cast<std::time_t>(itsSettings.max_age) ||
            (check_live && theLiveModels->count(info.model) == 0))
        {
          expired.push_back(item.first);
          remaining -= info.bytes;
        }
        else
          candidates.emplace_back(item.first, &info);
      }

      // Least recently used first, statistics based recipes before forced ones
      if (remaining > itsSettings.max_size)
      {
        std::sort(candidates.begin(),
                  candidates.end(),
                  [](const auto& a, const auto& b)
                  {
                    if (a.second->forced != b.second->forced)
                      return !a.second->forced;
                    return a.second->accessed < b.second->accessed;
                  });
        for (const auto& item : candidates)
        {
          if (remaining <= itsSettings.max_size)
            break;
          expired.push_back(item.first);
          remaining -= item.second->bytes;
        }
      }
      ++itsCounters.sweeps;
    }

    deleteFiles(expired);
    checkFreeSpace();
  }
  catch (...)
  {
    Fmi::Exception::Trace(BCP, "Precontour disk store sweep failed").printError();
  }
}

void PrecontourDiskStore::checkFreeSpace()
{
  struct statvfs info;
  if (statvfs(itsSettings.path.c_str(), &info) != 0)
  {
    itsWritable = false;
    return;
  }
  const auto free = static_cast<std::size_t>(info.f_bavail) * info.f_frsize;
  const bool writable = (free >= itsSettings.min_free);
  if (!writable && itsWritable.exchange(false))
    std::cerr << fmt::format(
        "Warning: precontour disk store writes stopped, free space {} MB is below {} MB in {}\n",
        free / (1024 * 1024),
        itsSettings.min_free / (1024 * 1024),
        itsSettings.path);
  else if (writable)
    itsWritable = true;
}

PrecontourDiskStore::Statistics PrecontourDiskStore::statistics() const
{
  std::scoped_lock lock(itsMutex);
  auto ret = itsCounters;
  ret.open = itsOpen;
  ret.writable = itsWritable;
  ret.files = itsFiles.size();
  ret.bytes = itsBytes;
  ret.models = itsModelKeys.size();
  return ret;
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
