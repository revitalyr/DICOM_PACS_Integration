module;

#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmnet/scu.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmdata/dcuid.h> // For UID constants

export module dicom_client;

import common;
import logging;

export namespace dicom_gateway {

export class IDicomClient {
public:
    virtual ~IDicomClient() = default;
    [[nodiscard]] virtual Expected<Bool> echo() = 0;
    [[nodiscard]] virtual Expected<Bool> store(const FilePath& file_path) = 0;
};

export class DicomClientFactory {
public:
    [[nodiscard]] static IDicomClientPtr create(const DicomServerConfig& config);
};

} // namespace dicom_gateway

// --- IMPLEMENTATION ---

namespace dicom_gateway { namespace {

class DicomClientImpl final : public IDicomClient {
public:
    explicit DicomClientImpl(const DicomServerConfig& config) : m_config(config) {}

    [[nodiscard]] Expected<Bool> echo() override {
        DcmSCU scu;
        if (auto status = configure_scu(scu); !status) {
            return std::unexpected(status.error());
        }

        if (scu.sendECHORequest(0).good()) { // Use 0 to auto-select the presentation context
            LOG_INFO_FMT("C-ECHO success to {}", m_config.m_host);
            return true;
        }
        return std::unexpected("C-ECHO failed");
    }

    [[nodiscard]] Expected<Bool> store(const FilePath& file_path) override {
        DcmSCU scu;
        if (auto status = configure_scu(scu); !status) {
            return std::unexpected(status.error());
        }

        OFList<OFString> ts;
        ts.push_back(UID_LittleEndianImplicitTransferSyntax);

        // Add Presentation Context for Storage
        scu.addPresentationContext(UID_CTImageStorage, ts, ASC_SC_ROLE_DEFAULT);
        scu.addPresentationContext(UID_MRImageStorage, ts, ASC_SC_ROLE_DEFAULT);
        scu.addPresentationContext(UID_SecondaryCaptureImageStorage, ts, ASC_SC_ROLE_DEFAULT);
        // In real code, better to add contexts based on the file itself

        if (scu.initNetwork().bad() || scu.negotiateAssociation().bad()) {
             return std::unexpected("Association negotiation failed");
        }

        Uint16 rspStatus = 0;
        if (scu.sendSTORERequest(0, file_path.string().c_str(), nullptr, rspStatus).good() && rspStatus == 0x0000) {
            LOG_INFO_FMT("C-STORE success for {}", file_path.string());
            return true;
        }
        
        return std::unexpected("C-STORE failed");
    }

private:
    DicomServerConfig m_config;

    Expected<void> configure_scu(DcmSCU& scu) {
        scu.setPeerHostName(m_config.m_host.c_str());
        scu.setPeerPort(m_config.m_port);
        scu.setPeerAETitle(m_config.m_called_aet.c_str());
        scu.setAETitle(m_config.m_calling_aet.c_str());
        scu.setConnectionTimeout(static_cast<Sint32>(m_config.m_timeout.count()));
        return {};
    }
};

} } // namespace dicom_gateway::anonymous

dicom_gateway::IDicomClientPtr dicom_gateway::DicomClientFactory::create(const DicomServerConfig& config) {
    return make_unique<DicomClientImpl>(config);
}