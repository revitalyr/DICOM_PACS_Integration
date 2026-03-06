module;
#include <dcmtk/dcmdata/dcdatset.h>

export module dicom_types;
import types;

export namespace dicom_types {

// Additional semantic aliases for routing
export using RoutingRuleName = String;
export using RoutingRuleDescription = String;
export using RoutingDestination = String;
export using RoutingReason = String;

export enum class RoutingDecisionKind {
    STORE_LOCAL,
    FORWARD_TO_PACS,
    TRANSCODE,
    REJECT
};

export struct RoutingDecision {
    RoutingDecisionKind m_kind;
    RoutingDestination m_destination;
    RoutingReason m_reason;
};

export struct ProcessingContext {
    StudyInstanceUID m_study_instance_uid;
    SeriesInstanceUID m_series_instance_uid;
    SOPInstanceUID m_sop_instance_uid;
    PatientId m_patient_id;
    PatientName m_patient_name;
    Modality m_modality;
    InstitutionName m_institution_name;
    StudyDate m_study_date;
    SeriesDate m_series_date;
    AccessionNumber m_accession_number;
};

export struct RoutingRule {
    RoutingRuleName m_name;
    RoutingRuleDescription m_description;
    void* m_condition = nullptr;
    RoutingDecisionKind m_decision;
    Vector<String> m_parameters;
};

// DcmDataset defined via #include in global module fragment
export using DcmDataset = ::DcmDataset;
export using DcmDatasetPtr = UniquePtr<::DcmDataset>;

} // namespace dicom_types