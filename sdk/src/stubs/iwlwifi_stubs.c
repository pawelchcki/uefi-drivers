#include "dde_mac80211.h"

/* Omitted optional FTM (Fine Timing Measurement), PTP hardware clock, and
 * IEEE 802.11 time-sync subsystems for freestanding UEFI iwlwifi.udrv. */
struct iwl_mvm;
struct iwl_rx_cmd_buffer;

int  iwl_mvm_ftm_start(struct iwl_mvm *mvm, struct ieee80211_vif *vif, struct cfg80211_pmsr_request *req) {
    (void)mvm; (void)vif; (void)req; return -EOPNOTSUPP;
}
void iwl_mvm_ftm_abort(struct iwl_mvm *mvm, struct cfg80211_pmsr_request *req) { (void)mvm; (void)req; }
void iwl_mvm_ftm_restart(struct iwl_mvm *mvm) { (void)mvm; }
void iwl_mvm_ftm_range_resp(struct iwl_mvm *mvm, struct iwl_rx_cmd_buffer *rxb) { (void)mvm; (void)rxb; }
void iwl_mvm_ftm_lc_notif(struct iwl_mvm *mvm, struct iwl_rx_cmd_buffer *rxb) { (void)mvm; (void)rxb; }
void iwl_mvm_ftm_initiator_smooth_config(struct iwl_mvm *mvm) { (void)mvm; }
void iwl_mvm_ftm_initiator_smooth_stop(struct iwl_mvm *mvm) { (void)mvm; }
int  iwl_mvm_ftm_start_responder(struct iwl_mvm *mvm, struct ieee80211_vif *vif, struct ieee80211_bss_conf *bss_conf) {
    (void)mvm; (void)vif; (void)bss_conf; return 0;
}
void iwl_mvm_ftm_restart_responder(struct iwl_mvm *mvm, struct ieee80211_vif *vif, struct ieee80211_bss_conf *bss_conf) {
    (void)mvm; (void)vif; (void)bss_conf;
}
void iwl_mvm_ftm_responder_clear(struct iwl_mvm *mvm, struct ieee80211_vif *vif) { (void)mvm; (void)vif; }
int  iwl_mvm_ftm_responder_stats(struct ieee80211_hw *hw, struct ieee80211_vif *vif, struct cfg80211_ftm_responder_stats *stats) {
    (void)hw; (void)vif; (void)stats; return -EOPNOTSUPP;
}

void iwl_mvm_ptp_init(struct iwl_mvm *mvm) { (void)mvm; }
void iwl_mvm_ptp_remove(struct iwl_mvm *mvm) { (void)mvm; }
u64  iwl_mvm_ptp_get_adj_time(struct iwl_mvm *mvm, u64 base_time) { (void)mvm; return base_time; }

void iwl_mvm_init_time_sync(void *data) { (void)data; }
int  iwl_mvm_time_sync_config(struct iwl_mvm *mvm, const u8 *addr, u32 protocols) {
    (void)mvm; (void)addr; (void)protocols; return -EOPNOTSUPP;
}
void iwl_mvm_time_sync_msmt_event(struct iwl_mvm *mvm, struct iwl_rx_cmd_buffer *rxb) { (void)mvm; (void)rxb; }
void iwl_mvm_time_sync_msmt_confirm_event(struct iwl_mvm *mvm, struct iwl_rx_cmd_buffer *rxb) { (void)mvm; (void)rxb; }
