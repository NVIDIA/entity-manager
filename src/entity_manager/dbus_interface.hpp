#pragma once

#include "configuration.hpp"

#include <boost/asio/io_context.hpp>
#include <nlohmann/json.hpp>
#include <phosphor-logging/lg2.hpp>
#include <sdbusplus/asio/connection.hpp>
#include <sdbusplus/asio/object_server.hpp>

#include <flat_map>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace dbus_interface
{

using JsonVariantType =
    std::variant<std::vector<std::string>, std::vector<double>, std::string,
                 int64_t, uint64_t, double, int32_t, uint32_t, int16_t,
                 uint16_t, uint8_t, bool>;

// Nvidia Added Code Start
// Boolean arrays are carried as std::vector<uint8_t>, see addArrayToDbus<bool>.
using DictVariantType =
    std::variant<bool, int64_t, uint64_t, double, std::string,
                 std::vector<uint8_t>, std::vector<int64_t>,
                 std::vector<uint64_t>, std::vector<double>,
                 std::vector<std::string>>;
using DictPropertyType = std::map<std::string, DictVariantType>;

// Converts a flat json object to an a{sv} property value. Empty arrays are
// omitted. Returns std::nullopt for nested objects or mixed-type arrays.
std::optional<DictPropertyType> jsonObjectToDict(const nlohmann::json& object);
// Nvidia Added Code End

class EMDBusInterface
{
  public:
    EMDBusInterface(boost::asio::io_context& io,
                    sdbusplus::asio::object_server& objServer,
                    const std::filesystem::path& schemaDirectory);

    std::shared_ptr<sdbusplus::asio::dbus_interface> createInterface(
        const sdbusplus::object_path& path, const std::string& interface,
        const std::string& parent, bool checkNull = false);

    std::vector<std::weak_ptr<sdbusplus::asio::dbus_interface>>&
        getDeviceInterfaces(const nlohmann::json& device);

    // Nvidia Added Code Start
    // Returns the names of the interfaces created since the last call and
    // forgets them. Used for the topology readiness check.
    std::vector<std::string> takeCreatedInterfaces()
    {
        return std::exchange(createdInterfaces, {});
    }
    // Nvidia Added Code End

    void createAddObjectMethod(const std::string& jsonPointerPath,
                               const sdbusplus::object_path& path,
                               nlohmann::json& systemConfiguration,
                               const std::string& board);

    void populateInterfaceFromJson(
        nlohmann::json& systemConfiguration, const std::string& jsonPointerPath,
        std::shared_ptr<sdbusplus::asio::dbus_interface>& iface,
        nlohmann::json& dict,
        sdbusplus::asio::PropertyPermission permission =
            sdbusplus::asio::PropertyPermission::readOnly,
        bool objectsAsDict = false);

    void createDeleteObjectMethod(
        const std::string& jsonPointerPath,
        const std::shared_ptr<sdbusplus::asio::dbus_interface>& iface,
        nlohmann::json& systemConfiguration);

  private:
    // Nvidia Added Code Start
    std::vector<std::string> createdInterfaces;
    // Nvidia Added Code End

    void addObject(
        const std::flat_map<std::string, JsonVariantType, std::less<>>& data,
        nlohmann::json& systemConfiguration, const std::string& jsonPointerPath,
        const sdbusplus::object_path& path, const std::string& board);

    // @brief: same as 'addObject', but operates on json
    void addObjectJson(nlohmann::json& newData,
                       nlohmann::json& systemConfiguration,
                       const std::string& jsonPointerPath,
                       const sdbusplus::object_path& path,
                       const std::string& board);

    boost::asio::io_context& io;
    sdbusplus::asio::object_server& objServer;

    std::flat_map<std::string,
                  std::vector<std::weak_ptr<sdbusplus::asio::dbus_interface>>,
                  std::less<>>
        inventory;

    const std::filesystem::path schemaDirectory;
};

void tryIfaceInitialize(
    std::shared_ptr<sdbusplus::asio::dbus_interface>& iface);

template <typename PropertyType>
void addArrayToDbus(const std::string& name, const nlohmann::json& array,
                    sdbusplus::asio::dbus_interface* iface,
                    sdbusplus::asio::PropertyPermission permission,
                    nlohmann::json& systemConfiguration,
                    const std::string& jsonPointerString)
{
    std::vector<PropertyType> values;
    for (const auto& property : array)
    {
        // Nvidia Added Code Start
        if (property.is_number())
        {
            values.emplace_back(property.get<PropertyType>());
        }
        else
        {
            auto ptr = property.get_ptr<const PropertyType*>();
            if (ptr != nullptr)
            {
                values.emplace_back(*ptr);
            }
        }
        // Nvidia Added Code End
    }

    if (permission == sdbusplus::asio::PropertyPermission::readOnly)
    {
        iface->register_property(name, values);
    }
    else
    {
        iface->register_property(
            name, values,
            [&systemConfiguration,
             jsonPointerString{std::string(jsonPointerString)}](
                const std::vector<PropertyType>& newVal,
                std::vector<PropertyType>& val) {
                val = newVal;
                if (!setJsonFromPointer(jsonPointerString, val,
                                        systemConfiguration))
                {
                    lg2::error("error setting json field");
                    return -1;
                }
                if (!writeJsonFiles(systemConfiguration))
                {
                    lg2::error("error setting json file");
                    return -1;
                }
                return 1;
            });
    }
}

// std::vector<bool> is specialized in C++ to use bit-packing, making its
// element reference type std::_Bit_reference, which sdbusplus cannot serialize.
// Represent boolean arrays as std::vector<uint8_t> on D-Bus to work around
// this.
template <>
inline void addArrayToDbus<bool>(
    const std::string& name, const nlohmann::json& array,
    sdbusplus::asio::dbus_interface* iface,
    sdbusplus::asio::PropertyPermission permission,
    nlohmann::json& systemConfiguration, const std::string& jsonPointerString)
{
    std::vector<uint8_t> values;
    for (const auto& property : array)
    {
        const auto* ptr = property.get_ptr<const nlohmann::json::boolean_t*>();
        if (ptr != nullptr)
        {
            values.emplace_back(*ptr ? 1 : 0);
        }
    }

    if (permission == sdbusplus::asio::PropertyPermission::readOnly)
    {
        iface->register_property(name, values);
    }
    else
    {
        iface->register_property(
            name, values,
            [&systemConfiguration,
             jsonPointerString{std::string(jsonPointerString)}](
                const std::vector<uint8_t>& newVal, std::vector<uint8_t>& val) {
                val = newVal;
                if (!setJsonFromPointer(jsonPointerString, val,
                                        systemConfiguration))
                {
                    lg2::error("error setting json field");
                    return -1;
                }
                if (!writeJsonFiles(systemConfiguration))
                {
                    lg2::error("error setting json file");
                    return -1;
                }
                return 1;
            });
    }
}

template <typename PropertyType>
void addProperty(const std::string& name, const PropertyType& value,
                 sdbusplus::asio::dbus_interface* iface,
                 nlohmann::json& systemConfiguration,
                 const std::string& jsonPointerString,
                 sdbusplus::asio::PropertyPermission permission)
{
    if (permission == sdbusplus::asio::PropertyPermission::readOnly)
    {
        iface->register_property(name, value);
        return;
    }
    iface->register_property(
        name, value,
        [&systemConfiguration,
         jsonPointerString{std::string(jsonPointerString)}](
            const PropertyType& newVal, PropertyType& val) {
            val = newVal;
            if (!setJsonFromPointer(jsonPointerString, val,
                                    systemConfiguration))
            {
                lg2::error("error setting json field");
                return -1;
            }
            if (!writeJsonFiles(systemConfiguration))
            {
                lg2::error("error setting json file");
                return -1;
            }
            return 1;
        });
}

template <typename PropertyType>
void addValueToDBus(const std::string& key, const nlohmann::json& value,
                    sdbusplus::asio::dbus_interface& iface,
                    sdbusplus::asio::PropertyPermission permission,
                    nlohmann::json& systemConfiguration,
                    const std::string& path)
{
    if (value.is_array())
    {
        addArrayToDbus<PropertyType>(key, value, &iface, permission,
                                     systemConfiguration, path);
    }
    else
    {
        addProperty(key, value.get<PropertyType>(), &iface, systemConfiguration,
                    path, permission);
    }
}

} // namespace dbus_interface
