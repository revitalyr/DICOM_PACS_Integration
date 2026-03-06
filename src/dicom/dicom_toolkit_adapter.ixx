module;

#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmdata/dctk.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <cstdio>

export module dicom_toolkit_adapter;

import common;
import logging;

export namespace dicom_gateway {

export class IDicomToolkitAdapter {
public:
    virtual ~IDicomToolkitAdapter() = default;

    [[nodiscard]] virtual Expected<String> get_string_value(const DcmDataset* dataset, const String& tag_str) = 0;
    [[nodiscard]] virtual Expected<void> save_dataset(DcmDataset* dataset, const FilePath& path) = 0;
    [[nodiscard]] virtual DcmDatasetPtr load_dataset(const FilePath& path) = 0;
};

export class DicomToolkitAdapterFactory {
public:
    [[nodiscard]] static IDicomToolkitAdapterPtr create();
};

} // namespace dicom_gateway

// --- IMPLEMENTATION ---

namespace dicom_gateway { namespace {

class DicomToolkitAdapterImpl final : public IDicomToolkitAdapter {
public:
    [[nodiscard]] Expected<String> get_string_value(const DcmDataset* dataset, const String& tag_str) override {
        if (!dataset) return std::unexpected("Dataset is null");

        DcmTagKey tag = parse_tag(tag_str);
        if (tag == DCM_UndefinedTagKey) {
            return std::unexpected("Invalid tag format: " + tag_str);
        }

        OFString value;
        // We use const_cast because findAndGetOFString in some DCMTK versions is not a const method,
        // despite only reading data.
        if (const_cast<DcmDataset*>(dataset)->findAndGetOFString(tag, value).good()) {
            return String(value.c_str());
        }
        return std::unexpected("Tag not found: " + tag_str);
    }

    [[nodiscard]] Expected<void> save_dataset(DcmDataset* dataset, const FilePath& path) override {
        if (!dataset) return std::unexpected("Dataset is null");

        DcmFileFormat fileformat(dataset);
        if (fileformat.saveFile(path.string().c_str()).good()) {
            return {};
        }
        return std::unexpected("Failed to save DICOM file: " + path.string());
    }

    [[nodiscard]] DcmDatasetPtr load_dataset(const FilePath& path) override {
        DcmFileFormat fileformat;
        if (fileformat.loadFile(path.string().c_str()).good()) {
            if (auto* dataset = fileformat.getDataset()) {
                // Clone dataset since DcmFileFormat owns the original
                return DcmDatasetPtr(dynamic_cast<DcmDataset*>(dataset->clone()));
            }
        }
        LOG_ERROR_FMT("Failed to load DICOM file: {}", path.string());
        return nullptr;
    }

private:
    DcmTagKey parse_tag(const String& tag_str) {
        unsigned int group = 0, element = 0;
        
        // We use std::from_chars (C++17) for parsing
        const char* ptr = tag_str.data();
        const char* end = tag_str.data() + tag_str.size();

        // Parse group
        auto res = std::from_chars(ptr, end, group, 16);
        if (res.ec != std::errc()) return DCM_UndefinedTagKey;
        
        ptr = res.ptr;
        // Skip separator ',' if present
        if (ptr < end && *ptr == ',') {
            ptr++;
        }

        // Parse element
        res = std::from_chars(ptr, end, element, 16);
        if (res.ec == std::errc()) {
             return DcmTagKey(static_cast<Uint16>(group), static_cast<Uint16>(element));
        }

        return DCM_UndefinedTagKey;
    }
};

} } // namespace

dicom_gateway::IDicomToolkitAdapterPtr dicom_gateway::DicomToolkitAdapterFactory::create() {
    return make_unique<DicomToolkitAdapterImpl>();
}