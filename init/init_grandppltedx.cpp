#define _REALLY_INCLUDE_SYS__SYSTEM_PROPERTIES_H_
#include <sys/_system_properties.h>

#include <android-base/file.h>
#include <android-base/properties.h>
#include <android-base/strings.h>

#include <cstring>
#include <string>
#include <vector>

#include "vendor_init.h"

namespace {

constexpr const char* kSimSlotPath = "/proc/simslot_count";

void property_override(const char* prop, const char* value, bool add = true) {
    auto pi = const_cast<prop_info*>(__system_property_find(prop));
    if (pi != nullptr) {
        __system_property_update(pi, value, strlen(value));
    } else if (add) {
        __system_property_add(prop, strlen(prop), value, strlen(value));
    }
}

void property_override_str(const std::string& prop, const std::string& value, bool add = true) {
    property_override(prop.c_str(), value.c_str(), add);
}

void replace_token_prop(const char* prop, const std::string& from, const std::string& to) {
    std::string cur = android::base::GetProperty(prop, "");
    if (cur.empty()) {
        return;
    }
    size_t pos = cur.find(from);
    if (pos == std::string::npos) {
        return;
    }
    cur.replace(pos, from.size(), to);
    property_override_str(prop, cur, false);
}

void detect_variant(std::string* out_model, std::string* out_device, std::string* out_market) {
    std::string em_model = android::base::GetProperty("ro.boot.em.model", "");
    std::string bootloader = android::base::GetProperty("ro.boot.bootloader", "");
    std::string connie_model;

    std::string cmdline;
    if (android::base::ReadFileToString("/proc/cmdline", &cmdline)) {
        for (const auto& tok : android::base::Split(cmdline, " \t\r\n")) {
            if (em_model.empty() && android::base::StartsWith(tok, "androidboot.em.model=")) {
                em_model = tok.substr(strlen("androidboot.em.model="));
            } else if (bootloader.empty() && android::base::StartsWith(tok, "androidboot.bootloader=")) {
                bootloader = tok.substr(strlen("androidboot.bootloader="));
            } else if (connie_model.empty() && android::base::StartsWith(tok, "connie=SM-G532")) {
                std::string val = tok.substr(strlen("connie="));
                size_t sep = val.find('_');
                connie_model = (sep != std::string::npos) ? val.substr(0, sep) : val;
            }
        }
    }

    if (em_model.empty()) {
        em_model = connie_model;
    }

    std::string model;
    if (android::base::StartsWith(em_model, "SM-G532MT")) {
        model = "SM-G532MT";
    } else if (android::base::StartsWith(em_model, "SM-G532F")) {
        model = "SM-G532F";
    } else if (android::base::StartsWith(em_model, "SM-G532G")) {
        model = "SM-G532G";
    } else if (android::base::StartsWith(em_model, "SM-G532M")) {
        model = "SM-G532M";
    } else if (android::base::StartsWith(em_model, "SM-G532")) {
        size_t slash = em_model.find('/');
        model = (slash != std::string::npos) ? em_model.substr(0, slash) : em_model;
    }

    if (model.empty()) {
        if (android::base::StartsWith(bootloader, "G532MT")) {
            model = "SM-G532MT";
        } else if (android::base::StartsWith(bootloader, "G532F")) {
            model = "SM-G532F";
        } else if (android::base::StartsWith(bootloader, "G532G")) {
            model = "SM-G532G";
        } else if (android::base::StartsWith(bootloader, "G532M")) {
            model = "SM-G532M";
        }
    }

    if (model.empty()) {
        model = "SM-G532G";
    }

    *out_model = model;
    if (model == "SM-G532F") {
        *out_device = "grandppltexx";
        *out_market = "Galaxy Grand Prime+";
    } else if (model == "SM-G532M") {
        *out_device = "grandpplteub";
        *out_market = "Galaxy J2 Prime";
    } else if (model == "SM-G532MT") {
        *out_device = "grandppltedtv";
        *out_market = "Galaxy J2 Prime TV";
    } else {
        *out_device = "grandppltedx";
        *out_market = "Galaxy J2 Prime";
    }
}

void configure_sim_slots() {
    std::string raw;
    std::string digits;
    if (android::base::ReadFileToString(kSimSlotPath, &raw)) {
        for (char c : raw) {
            if (c >= '0' && c <= '9') {
                digits.push_back(c);
            }
        }
    }

    if (digits == "1") {
        property_override("ro.multisim.simslotcount", "1");
        property_override("ro.telephony.sim_slots.count", "1");
        property_override("persist.radio.multisim.config", "none");
    } else {
        property_override("ro.multisim.simslotcount", "2");
        property_override("ro.telephony.sim_slots.count", "2");
        property_override("persist.radio.multisim.config", "dsds");
    }
    property_override("ro.multisim.set_audio_params", "true");
}

}  // namespace

void vendor_load_properties() {
    std::string model;
    std::string device;
    std::string market;
    detect_variant(&model, &device, &market);

    const std::string lineage_name = "lineage_" + device;
    property_override_str("ro.product.model", model);
    property_override_str("ro.product.device", device);
    property_override_str("ro.product.name", lineage_name);
    property_override_str("ro.product.marketname", market);
    property_override_str("ro.lineage.device", device);
    property_override_str("ro.usb.product_string", market);

    static const char* kPartitions[] = {
        "system", "vendor", "odm", "system_ext", "product", "vendor_dlkm",
    };
    for (const char* part : kPartitions) {
        std::string prefix = std::string("ro.product.") + part + ".";
        property_override_str(prefix + "model", model);
        property_override_str(prefix + "device", device);
        property_override_str(prefix + "name",
                              std::strcmp(part, "system") == 0 ? lineage_name : device);
    }

    if (device != "grandppltedx") {
        replace_token_prop("ro.lineage.version", "grandppltedx", device);
        replace_token_prop("ro.lineage.display.version", "grandppltedx", device);
        replace_token_prop("ro.build.flavor", "grandppltedx", device);
        replace_token_prop("ro.build.description", "grandppltedx", device);
    }

    configure_sim_slots();
}
