package fm.a2d.sf;

import android.content.Context;
import android.content.SharedPreferences;
import android.content.SharedPreferences.OnSharedPreferenceChangeListener;
import android.os.Bundle;
import android.preference.ListPreference;
import android.preference.Preference;
import android.preference.PreferenceActivity;

public class set_act extends PreferenceActivity implements OnSharedPreferenceChangeListener {

  private static final String[] PREF_KEYS = {
    "tuner_band",
    "audio_output",
    "tuner_stereo",
    "tuner_rds_state"
  };

  private SharedPreferences m_sp = null;
  private Context m_context = null;

  private com_api com_api_get(Context context) {
    if (gui_act.m_com_api == null) gui_act.m_com_api = new com_api(context);
    return gui_act.m_com_api;
  }

  @Override
  protected void onCreate(Bundle savedInstanceState) {
    super.onCreate(savedInstanceState);
    getPreferenceManager().setSharedPreferencesName(com_uti.prefs_file);
    addPreferencesFromResource(R.xml.prefs);
    m_context = this;
    m_sp = com_uti.sp_get(m_context);
    for (String key : PREF_KEYS) summary_set(key);
  }

  private void summary_set(String key) {
    Preference pref = findPreference(key);
    if (pref instanceof ListPreference) {
      ListPreference lp = (ListPreference) pref;
      CharSequence entry = lp.getEntry();
      if (entry == null || entry.length() == 0) {
        lp.setValueIndex(0);
        entry = lp.getEntry();
      }
      if (entry != null) lp.setSummary(entry);
    }
  }

  @Override
  protected void onResume() {
    super.onResume();
    if (m_sp != null) m_sp.registerOnSharedPreferenceChangeListener(this);
  }

  @Override
  protected void onPause() {
    super.onPause();
    if (m_sp != null) m_sp.unregisterOnSharedPreferenceChangeListener(this);
  }

  @Override
  public void onSharedPreferenceChanged(SharedPreferences sp, String key) {
    summary_set(key);
    com_api api = com_api_get(m_context);
    if (api == null) return;
    String val = sp.getString(key, "");
    if (val != null && val.length() > 0) {
      api.key_set(key, val);
    }
  }
}
