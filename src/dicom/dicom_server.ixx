module;

#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmnet/scp.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcuid.h> // For UID constants
#include <dcmtk/dcmnet/assoc.h> // For ASC_ and T_ASC_ constants
#include <thread> // For std::this_thread

export module dicom_server;

import common;
import logging;
// import session_manager;  // Temporarily commented out due to MSVC ICE

export namespace dicom_gateway {

export class IDicomServer {
public:
    virtual ~IDicomServer() = default;
    [[nodiscard]] virtual Expected<void> start() = 0;
    virtual void stop() = 0;
    [[nodiscard]] virtual bool is_running() const = 0;
};

export class DicomServerFactory {
public:
    [[nodiscard]] static IDicomServerPtr create(const DicomServerConfig& config);
};

} // namespace dicom_gateway

// --- IMPLEMENTATION ---

namespace dicom_gateway { namespace {

/**
 * @brief Custom Service Class Provider (SCP) for the gateway.
 *
 * This class inherits from DcmSCP and overrides the necessary handlers
 * to process incoming DICOM associations and data (e.g., C-STORE requests).
 */
class GatewaySCP : public DcmSCP
{
public:
    GatewaySCP() = default;

protected:
    /**
     * @brief Handles an incoming C-STORE request.
     * This method is called by the DCMTK network listener when a peer sends a DICOM object.
     * We override the standard handler to intercept the dataset in memory.
     */
    OFCondition handleSTORERequest(T_DIMSE_C_StoreRQ& reqMessage,
                                   const T_ASC_PresentationContextID presID,
                                   DcmDataset*& reqDataset) override
    {
        // 1. Receive the dataset from the network into memory
        // The base class method allocates reqDataset if it is NULL.
        OFCondition cond = receiveSTORERequest(reqMessage, presID, reqDataset);
        if (cond.bad()) {
            return cond;
        }

        // 2. Process the dataset (create session and store)
        // DcmSCP helper methods provide the AE titles directly.
        OFString callingAET = getPeerAETitle();
        OFString calledAET = getCalledAETitle();

        // Temporarily commented out due to missing session_manager
        //auto session = SessionManager::instance().create_session(callingAET.c_str(), calledAET.c_str());
        //session->set_state(SessionState::ReceivingData);

        // We clone the dataset because DcmSCP manages the lifecycle of reqDataset (it reuses/deletes it).
        //if (reqDataset) {
        //    session->add_dataset(make_unique<DcmDataset>(*reqDataset));
        //}

        // 3. Send the C-STORE response
        // We assume success here. Real logic might validate the dataset first.
        return sendSTOREResponse(presID, reqMessage, STATUS_Success);
    }
};

class DicomServerImpl final : public IDicomServer {
public:
    explicit DicomServerImpl(const DicomServerConfig& config) : m_config(config) {}
    
    ~DicomServerImpl() override {
        stop();
    }

    [[nodiscard]] Expected<void> start() override {
        if (m_running.load()) return {};
        
        m_running.store(true);
        m_worker_thread = JThread([this](StopToken stoken) { this->run(stoken); });
        LOG_INFO_FMT("DICOM Server started on port {}", m_config.m_port);
        return {};
    }

    void stop() override {
        if (m_running.exchange(false)) {
            LOG_INFO("DICOM Server stopped");
        }
    }

    [[nodiscard]] bool is_running() const override {
        return m_running.load();
    }

private:
    DicomServerConfig m_config;
    std::atomic<bool> m_running{false};
    JThread m_worker_thread;

    void run(StopToken stoken) {
        GatewaySCP scp;
        scp.setPort(m_config.m_port);
        scp.setAETitle(m_config.m_called_aet.c_str());
        
        // Allow Presentation Contexts
        OFList<OFString> ts;
        ts.push_back(UID_LittleEndianImplicitTransferSyntax);
        ts.push_back(UID_LittleEndianExplicitTransferSyntax);
        ts.push_back(UID_BigEndianExplicitTransferSyntax);
        scp.addPresentationContext(UID_VerificationSOPClass, {UID_LittleEndianImplicitTransferSyntax}, ASC_SC_ROLE_DEFAULT);
        scp.addPresentationContext(UID_CTImageStorage, ts, ASC_SC_ROLE_DEFAULT);
        scp.addPresentationContext(UID_MRImageStorage, ts, ASC_SC_ROLE_DEFAULT);
        scp.addPresentationContext(UID_SecondaryCaptureImageStorage, ts, ASC_SC_ROLE_DEFAULT);
        
        while (!stoken.stop_requested() && m_running.load()) {
            // listen() is a blocking call that waits for and then handles a complete association.
            scp.listen();
        }
    }
};

} } // namespace

dicom_gateway::IDicomServerPtr dicom_gateway::DicomServerFactory::create(const DicomServerConfig& config) {
    return make_unique<DicomServerImpl>(config);
}