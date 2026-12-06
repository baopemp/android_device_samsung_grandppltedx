package fm.a2d.sf;

import android.app.Activity;
import android.app.AlertDialog;
import android.app.Dialog;
import android.content.Context;
import android.content.DialogInterface;
import android.content.Intent;
import android.graphics.Color;
import android.media.AudioManager;
import android.media.audiofx.AudioEffect;
import android.os.Bundle;
import android.os.Handler;
import android.text.TextUtils;
import android.util.DisplayMetrics;
import android.view.LayoutInflater;
import android.view.Menu;
import android.view.View;
import android.view.Window;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.ImageButton;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.RadioButton;
import android.widget.RadioGroup;
import android.widget.RelativeLayout;
import android.widget.TextView;

public class gui_gui implements gui_gap {

  private final Context m_context;
  private final Activity m_gui_act;
  private final com_api m_com_api;

  private TextView m_tv_rssi = null;
  private TextView m_tv_svc_phase = null;
  private TextView m_tv_pilot = null;
  private TextView m_tv_band = null;
  private TextView m_tv_freq = null;
  private TextView m_tv_ps = null;
  private TextView m_tv_rt = null;

  private ImageView m_iv_seekup = null;
  private ImageView m_iv_seekdn = null;
  private ImageView m_iv_prev = null;
  private ImageView m_iv_next = null;
  private ImageView m_iv_paupla = null;
  private ImageView m_iv_stop = null;
  private ImageView m_iv_output = null;
  private ImageView m_iv_volume = null;
  private ImageView m_iv_menu = null;
  private ImageView m_iv_pwr = null;

  private RadioButton rb_band_eu = null;
  private RadioButton rb_band_us = null;
  private RadioButton rb_band_uu = null;
  private CheckBox cb_speaker = null;
  private CheckBox cb_tuner_stereo = null;

  private final ImageButton[] m_preset_ib = new ImageButton[com_api.chass_preset_max];
  private final TextView[] m_preset_tv = new TextView[com_api.chass_preset_max];
  private final String[] m_preset_freq = new String[com_api.chass_preset_max];
  private final String[] m_preset_name = new String[com_api.chass_preset_max];
  private int m_presets_curr = 0;
  private int cur_preset_idx = 0;

  private int pixel_width = 540;
  private gui_dia m_dial = null;
  private Handler delay_dial_handler = null;
  private Runnable delay_dial_runnable = null;
  private final double freq_at_210 = 85200;
  private final double freq_percent_factor = 251.5;
  private int last_dial_freq = -1;
  private String last_rt = "";

  private static final int FREQ_SET_DIALOG = 5;
  private static final int GUI_MENU_DIALOG = 6;
  private static final int GUI_ABOUT_DIALOG = 7;
  private static final int PRESET_CHANGE_DIALOG = 12;
  private static final int PRESET_RENAME_DIALOG = 14;

  private static final int MENU_SET = 0;
  private static final int MENU_EQ = 1;
  private static final int MENU_ABOUT = 2;

  public gui_gui(Context c, com_api the_com_api) {
    m_context = c;
    m_gui_act = (Activity) c;
    m_com_api = the_com_api;
  }

  @Override
  public boolean gap_state_set(String state) {
    if ("Start".equals(state)) return gui_start();
    return true;
  }

  private boolean gui_start() {
    com_uti.strict_mode_set(false);

    DisplayMetrics dm = new DisplayMetrics();
    m_gui_act.getWindowManager().getDefaultDisplay().getMetrics(dm);
    pixel_width = dm.widthPixels;

    m_gui_act.requestWindowFeature(Window.FEATURE_NO_TITLE);
    m_gui_act.setContentView(R.layout.gui_gui_layout);

    LinearLayout.LayoutParams flParams = new LinearLayout.LayoutParams(pixel_width, LinearLayout.LayoutParams.MATCH_PARENT);
    FrameLayout new_fl = (FrameLayout) m_gui_act.findViewById(R.id.new_fl);
    new_fl.setLayoutParams(flParams);
    FrameLayout old_fl = (FrameLayout) m_gui_act.findViewById(R.id.old_fl);
    old_fl.setLayoutParams(flParams);

    dial_init();

    m_tv_band = (TextView) m_gui_act.findViewById(R.id.tv_band);
    m_tv_pilot = (TextView) m_gui_act.findViewById(R.id.tv_pilot);
    m_tv_rssi = (TextView) m_gui_act.findViewById(R.id.tv_rssi);
    m_tv_svc_phase = (TextView) m_gui_act.findViewById(R.id.tv_svc_phase);
    m_tv_ps = (TextView) m_gui_act.findViewById(R.id.tv_ps);
    m_tv_rt = (TextView) m_gui_act.findViewById(R.id.tv_rt);
    m_tv_freq = (TextView) m_gui_act.findViewById(R.id.tv_freq);
    m_tv_freq.setOnClickListener(short_click_lstnr);

    m_iv_seekdn = (ImageView) m_gui_act.findViewById(R.id.iv_seekdn);
    m_iv_seekdn.setOnClickListener(short_click_lstnr);
    m_iv_seekup = (ImageView) m_gui_act.findViewById(R.id.iv_seekup);
    m_iv_seekup.setOnClickListener(short_click_lstnr);
    m_iv_prev = (ImageView) m_gui_act.findViewById(R.id.iv_prev);
    m_iv_prev.setOnClickListener(short_click_lstnr);
    m_iv_next = (ImageView) m_gui_act.findViewById(R.id.iv_next);
    m_iv_next.setOnClickListener(short_click_lstnr);
    m_iv_paupla = (ImageView) m_gui_act.findViewById(R.id.iv_paupla);
    m_iv_paupla.setOnClickListener(short_click_lstnr);
    m_iv_stop = (ImageView) m_gui_act.findViewById(R.id.iv_stop);
    m_iv_stop.setOnClickListener(short_click_lstnr);
    m_iv_output = (ImageView) m_gui_act.findViewById(R.id.iv_output);
    m_iv_output.setOnClickListener(short_click_lstnr);
    m_iv_volume = (ImageView) m_gui_act.findViewById(R.id.iv_volume);
    m_iv_volume.setOnClickListener(short_click_lstnr);
    m_iv_menu = (ImageView) m_gui_act.findViewById(R.id.iv_menu);
    m_iv_menu.setOnClickListener(short_click_lstnr);

    rb_band_eu = (RadioButton) m_gui_act.findViewById(R.id.rb_band_eu);
    rb_band_us = (RadioButton) m_gui_act.findViewById(R.id.rb_band_us);
    rb_band_uu = (RadioButton) m_gui_act.findViewById(R.id.rb_band_uu);
    cb_speaker = (CheckBox) m_gui_act.findViewById(R.id.cb_speaker);
    cb_tuner_stereo = (CheckBox) m_gui_act.findViewById(R.id.cb_tuner_stereo);

    m_tv_rt.setTextColor(Color.WHITE);
    m_tv_ps.setTextColor(Color.WHITE);

    presets_setup(Color.WHITE);
    gui_pwr_update(false);

    int startCount = com_uti.prefs_get(m_context, "gui_start_count", 0) + 1;
    com_uti.prefs_set(m_context, "gui_start_count", startCount);

    if (startCount <= 1) {
      String cc = com_uti.country_get(m_context).toUpperCase();
      tuner_band_set(("US".equals(cc) || "CA".equals(cc) || "MX".equals(cc)) ? "US" : "EU");
    }

    String band = com_uti.prefs_get(m_context, "tuner_band", "EU");
    tuner_band_set(band);
    rb_band_eu.setChecked("EU".equals(m_com_api.tuner_band));
    rb_band_us.setChecked("US".equals(m_com_api.tuner_band));
    rb_band_uu.setChecked("UU".equals(m_com_api.tuner_band));

    load_prefs();

    if (!"Start".equals(m_com_api.tuner_state)) {
      m_com_api.key_set("audio_state", "Start");
    }
    return true;
  }

  private void dial_init() {
    RelativeLayout freq_dial_rl = (RelativeLayout) m_gui_act.findViewById(R.id.freq_dial);
    RelativeLayout.LayoutParams lp_dial = new RelativeLayout.LayoutParams(
        RelativeLayout.LayoutParams.MATCH_PARENT, RelativeLayout.LayoutParams.MATCH_PARENT);
    int dial_size = (pixel_width * 7) / 8;
    m_dial = new gui_dia(m_context, R.drawable.freq_dial_needle, -1, dial_size, dial_size);
    lp_dial.addRule(RelativeLayout.CENTER_IN_PARENT);
    freq_dial_rl.addView(m_dial, lp_dial);

    RelativeLayout.LayoutParams lp_power = new RelativeLayout.LayoutParams(
        RelativeLayout.LayoutParams.WRAP_CONTENT, RelativeLayout.LayoutParams.WRAP_CONTENT);
    lp_power.addRule(RelativeLayout.CENTER_IN_PARENT);
    m_iv_pwr = new ImageView(m_context);
    m_iv_pwr.setImageResource(R.drawable.dial_power_off);
    freq_dial_rl.addView(m_iv_pwr, lp_power);

    m_dial.listener_set(new gui_dia.gui_dia_listener() {
      private int pending_freq = 0;

      @Override
      public boolean prev_go() {
        if (!"Start".equals(m_com_api.tuner_state)) return false;
        m_com_api.key_set("tuner_freq", "Down");
        return true;
      }

      @Override
      public boolean next_go() {
        if (!"Start".equals(m_com_api.tuner_state)) return false;
        m_com_api.key_set("tuner_freq", "Up");
        return true;
      }

      @Override
      public boolean state_chngd() {
        if ("Start".equals(m_com_api.audio_state)) m_com_api.key_set("tuner_state", "Stop");
        else m_com_api.key_set("audio_state", "Start");
        return true;
      }

      @Override
      public boolean freq_go() {
        if (!"Start".equals(m_com_api.tuner_state)) return false;
        if (pending_freq < com_uti.band_freq_lo || pending_freq > com_uti.band_freq_hi) return false;
        m_com_api.key_set("tuner_freq", Integer.toString(pending_freq));
        return true;
      }

      @Override
      public boolean dial_chngd(double angle) {
        if (!"Start".equals(m_com_api.tuner_state)) return false;
        int freq = dial_freq_get(angle);
        freq = ((freq + 25) / 50) * 50;
        if (freq < com_uti.band_freq_lo || freq > com_uti.band_freq_hi) return false;
        freq = com_uti.tnru_freq_enforce(freq);
        dial_freq_set(freq);
        pending_freq = freq;

        if (delay_dial_handler != null && delay_dial_runnable != null) {
          delay_dial_handler.removeCallbacks(delay_dial_runnable);
        } else if (delay_dial_handler == null) {
          delay_dial_handler = new Handler();
        }
        delay_dial_runnable = new Runnable() {
          @Override
          public void run() {
            m_com_api.key_set("tuner_freq", Integer.toString(pending_freq));
          }
        };
        delay_dial_handler.postDelayed(delay_dial_runnable, 50);
        return true;
      }
    });
  }

  private int dial_freq_get(double angle) {
    double percent = (angle + 150) / 3.0;
    return (int) (freq_percent_factor * percent + freq_at_210);
  }

  private void dial_freq_set(int freq) {
    if (last_dial_freq == freq || m_dial == null) return;
    last_dial_freq = freq;
    double percent = (freq - freq_at_210) / freq_percent_factor;
    double angle = (percent * 3.0) - 150.0;
    m_dial.dial_angle_set(angle);
  }

  private void presets_setup(int clr) {
    int[] tvIds = {
      R.id.tv_preset_0, R.id.tv_preset_1, R.id.tv_preset_2, R.id.tv_preset_3,
      R.id.tv_preset_4, R.id.tv_preset_5, R.id.tv_preset_6, R.id.tv_preset_7,
      R.id.tv_preset_8, R.id.tv_preset_9, R.id.tv_preset_10, R.id.tv_preset_11,
      R.id.tv_preset_12, R.id.tv_preset_13, R.id.tv_preset_14, R.id.tv_preset_15
    };
    int[] ibIds = {
      R.id.ib_preset_0, R.id.ib_preset_1, R.id.ib_preset_2, R.id.ib_preset_3,
      R.id.ib_preset_4, R.id.ib_preset_5, R.id.ib_preset_6, R.id.ib_preset_7,
      R.id.ib_preset_8, R.id.ib_preset_9, R.id.ib_preset_10, R.id.ib_preset_11,
      R.id.ib_preset_12, R.id.ib_preset_13, R.id.ib_preset_14, R.id.ib_preset_15
    };

    for (int idx = 0; idx < com_api.chass_preset_max; idx++) {
      m_preset_tv[idx] = (TextView) m_gui_act.findViewById(tvIds[idx]);
      m_preset_ib[idx] = (ImageButton) m_gui_act.findViewById(ibIds[idx]);
      m_preset_ib[idx].setOnClickListener(preset_select_lstnr);
      m_preset_ib[idx].setOnLongClickListener(preset_change_lstnr);

      String name = com_uti.prefs_get(m_context, "chass_preset_name_" + idx, "");
      String freq = com_uti.prefs_get(m_context, "chass_preset_freq_" + idx, "");
      if (freq.length() > 0) {
        m_presets_curr = idx + 1;
        m_preset_freq[idx] = freq;
        m_preset_name[idx] = name;
        m_preset_tv[idx].setText(name.length() > 0 ? name : Double.toString(((double) com_uti.int_get(freq)) / 1000.0));
        m_preset_ib[idx].setImageResource(R.drawable.transparent);
      } else {
        m_preset_freq[idx] = "";
        m_preset_name[idx] = "";
      }
      m_preset_tv[idx].setTextColor(clr);
    }
  }

  private void text_default() {
    m_tv_pilot.setText("");
    m_tv_band.setText("");
    m_tv_rssi.setText("");
    m_tv_ps.setText("FM Radio");
    m_tv_rt.setText("");
    m_tv_rt.setSelected(true);
  }

  private void eq_start() {
    try {
      int sessId = com_uti.int_get(m_com_api.audio_sessid);
      Intent i = new Intent(AudioEffect.ACTION_DISPLAY_AUDIO_EFFECT_CONTROL_PANEL);
      i.putExtra(AudioEffect.EXTRA_AUDIO_SESSION, sessId);
      m_gui_act.startActivityForResult(i, 0);
    } catch (Throwable ignored) {}
  }

  @Override
  public Dialog gap_dialog_create(int id, Bundle args) {
    switch (id) {
      case GUI_MENU_DIALOG: return gui_menu_dialog_create();
      case GUI_ABOUT_DIALOG: return gui_about_dialog_create();
      case FREQ_SET_DIALOG: return freq_set_dialog_create();
      case PRESET_CHANGE_DIALOG: return preset_change_dialog_create();
      case PRESET_RENAME_DIALOG: return preset_rename_dialog_create();
      default: return null;
    }
  }

  private Dialog gui_about_dialog_create() {
    AlertDialog.Builder dlg = new AlertDialog.Builder(m_context);
    dlg.setTitle("FM Radio");
    dlg.setMessage("Native MediaTek MT6737T / MT6627 FM Radio for Galaxy J2 Prime (SM-G532G).");
    dlg.setPositiveButton("OK", null);
    return dlg.create();
  }

  private Dialog gui_menu_dialog_create() {
    AlertDialog.Builder dlg = new AlertDialog.Builder(m_context);
    dlg.setTitle("FM Radio");
    String[] items = {"Settings", "EQ", "About"};
    dlg.setItems(items, new DialogInterface.OnClickListener() {
      @Override
      public void onClick(DialogInterface dialog, int item) {
        gap_menu_select(item);
      }
    });
    return dlg.create();
  }

  @Override
  public boolean gap_menu_create(Menu menu) {
    menu.add(Menu.NONE, MENU_SET, Menu.NONE, "Settings").setIcon(R.drawable.ic_menu_preferences);
    menu.add(Menu.NONE, MENU_EQ, Menu.NONE, "EQ");
    menu.add(Menu.NONE, MENU_ABOUT, Menu.NONE, "About");
    return true;
  }

  @Override
  public boolean gap_menu_select(int itemid) {
    switch (itemid) {
      case MENU_SET:
        m_gui_act.startActivity(new Intent(m_context, set_act.class));
        return true;
      case MENU_EQ:
        eq_start();
        return true;
      case MENU_ABOUT:
        m_gui_act.showDialog(GUI_ABOUT_DIALOG);
        return true;
      default:
        return false;
    }
  }

  private Dialog freq_set_dialog_create() {
    final View v = LayoutInflater.from(m_context).inflate(R.layout.edit_number, null);
    AlertDialog.Builder dlg = new AlertDialog.Builder(m_context);
    dlg.setTitle("Set Frequency");
    dlg.setView(v);
    dlg.setPositiveButton("OK", new DialogInterface.OnClickListener() {
      @Override
      public void onClick(DialogInterface dialog, int whichButton) {
        EditText et = (EditText) v.findViewById(R.id.edit_number);
        freq_set(String.valueOf(et.getEditableText()));
      }
    });
    dlg.setNegativeButton("Cancel", null);
    return dlg.create();
  }

  private Dialog preset_rename_dialog_create() {
    final View v = LayoutInflater.from(m_context).inflate(R.layout.edit_text, null);
    AlertDialog.Builder dlg = new AlertDialog.Builder(m_context);
    dlg.setTitle("Preset Rename");
    dlg.setView(v);
    dlg.setPositiveButton("OK", new DialogInterface.OnClickListener() {
      @Override
      public void onClick(DialogInterface dialog, int whichButton) {
        EditText et = (EditText) v.findViewById(R.id.edit_text);
        preset_rename(cur_preset_idx, String.valueOf(et.getEditableText()));
      }
    });
    dlg.setNegativeButton("Cancel", null);
    return dlg.create();
  }

  private Dialog preset_change_dialog_create() {
    AlertDialog.Builder dlg = new AlertDialog.Builder(m_context);
    dlg.setTitle("Preset");
    String[] items = {"Replace", "Rename", "Delete"};
    dlg.setItems(items, new DialogInterface.OnClickListener() {
      @Override
      public void onClick(DialogInterface dialog, int item) {
        if (item == 0) preset_set(cur_preset_idx);
        else if (item == 1) m_gui_act.showDialog(PRESET_RENAME_DIALOG);
        else if (item == 2) preset_delete(cur_preset_idx);
      }
    });
    return dlg.create();
  }

  private void freq_set(String nFreq) {
    if (TextUtils.isEmpty(nFreq)) return;
    float ffreq;
    try {
      ffreq = Float.parseFloat(nFreq);
    } catch (Throwable t) {
      return;
    }
    int freq = (int) (ffreq * 1000.0f);
    if (freq >= 40000000) freq /= 1000;
    else if (freq >= 4000000) freq /= 100;
    else if (freq >= 400000) freq /= 10;
    if (freq >= com_uti.band_freq_lo && freq <= com_uti.band_freq_hi) {
      m_com_api.key_set("tuner_freq", Integer.toString(freq));
    }
  }

  private void gui_pwr_update(boolean pwr) {
    m_iv_stop.setImageResource(pwr ? R.drawable.dial_power_on_250sc : R.drawable.dial_power_off_250sc);
    m_iv_pwr.setImageResource(pwr ? R.drawable.dial_power_on : R.drawable.dial_power_off);
    if (!pwr) text_default();

    m_iv_seekup.setEnabled(pwr);
    m_iv_seekdn.setEnabled(pwr);
    m_tv_rt.setEnabled(pwr);
    for (int idx = 0; idx < com_api.chass_preset_max; idx++) {
      m_preset_ib[idx].setEnabled(pwr);
    }
  }

  @Override
  public void gap_service_update(Intent intent) {
    boolean pwr = "Start".equals(m_com_api.tuner_state);
    gui_pwr_update(pwr);

    String status = !pwr ? "Off" : ("Start".equals(m_com_api.audio_state) ? m_com_api.audio_output : "Muted");
    m_tv_svc_phase.setText(status);

    m_iv_paupla.setImageResource("Start".equals(m_com_api.audio_state) ? R.drawable.sel_pause : R.drawable.btn_play);

    boolean spk = "Speaker".equals(m_com_api.audio_output);
    m_iv_output.setImageResource(spk ? android.R.drawable.stat_sys_headset : android.R.drawable.ic_lock_silent_mode_off);
    cb_speaker.setChecked(spk);
    cb_tuner_stereo.setChecked(!"Mono".equals(m_com_api.tuner_stereo));

    rb_band_eu.setChecked("EU".equals(m_com_api.tuner_band));
    rb_band_us.setChecked("US".equals(m_com_api.tuner_band));
    rb_band_uu.setChecked("UU".equals(m_com_api.tuner_band));

    int ifreq = (int) (com_uti.double_get(m_com_api.tuner_freq) * 1000.0);
    ifreq = com_uti.tnru_freq_fix(ifreq + 25);
    if (ifreq >= 50000 && ifreq < 500000) {
      dial_freq_set(ifreq);
      m_tv_freq.setText(Double.toString((double) ifreq / 1000.0));
    }

    m_tv_rssi.setText(m_com_api.tuner_rssi);
    if ("Mono".equals(m_com_api.tuner_pilot)) m_tv_pilot.setText("M");
    else if ("Stereo".equals(m_com_api.tuner_pilot)) m_tv_pilot.setText("S");
    else m_tv_pilot.setText("");

    m_tv_band.setText(m_com_api.tuner_band);
    if (m_com_api.tuner_rds_ps.length() > 0) m_tv_ps.setText(m_com_api.tuner_rds_ps);

    if (!last_rt.equals(m_com_api.tuner_rds_rt)) {
      last_rt = m_com_api.tuner_rds_rt;
      m_tv_rt.setText(m_com_api.tuner_rds_rt);
      m_tv_rt.setSelected(true);
    }
  }

  private void preset_delete(int idx) {
    m_preset_tv[idx].setText("");
    m_preset_freq[idx] = "";
    m_preset_name[idx] = "";
    m_preset_ib[idx].setImageResource(R.drawable.btn_preset);
    m_com_api.key_set("chass_preset_name_" + idx, "delete", "chass_preset_freq_" + idx, "delete");
  }

  private void preset_rename(int idx, String name) {
    m_preset_tv[idx].setText(name);
    m_preset_name[idx] = name;
    m_com_api.key_set("chass_preset_name_" + idx, name, "chass_preset_freq_" + idx, m_preset_freq[idx]);
  }

  private void preset_set(int idx) {
    if (idx >= com_api.chass_preset_max) return;
    String freq_text = m_com_api.tuner_rds_ps.trim().length() > 0 ? m_com_api.tuner_rds_ps.trim() : m_com_api.tuner_freq;
    if (m_presets_curr < idx + 1) m_presets_curr = idx + 1;
    m_preset_tv[idx].setText(freq_text);
    m_preset_name[idx] = freq_text;
    m_preset_freq[idx] = m_com_api.tuner_freq;
    m_com_api.key_set("chass_preset_name_" + idx, freq_text, "chass_preset_freq_" + idx, m_com_api.tuner_freq);
    m_preset_ib[idx].setImageResource(R.drawable.transparent);
  }

  private final View.OnClickListener preset_select_lstnr = new View.OnClickListener() {
    @Override
    public void onClick(View v) {
      for (int idx = 0; idx < com_api.chass_preset_max; idx++) {
        if (v == m_preset_ib[idx]) {
          if (m_preset_freq[idx].length() == 0) preset_set(idx);
          else freq_set(m_preset_freq[idx]);
          return;
        }
      }
    }
  };

  private final View.OnLongClickListener preset_change_lstnr = new View.OnLongClickListener() {
    @Override
    public boolean onLongClick(View v) {
      for (int idx = 0; idx < com_api.chass_preset_max; idx++) {
        if (v == m_preset_ib[idx]) {
          cur_preset_idx = idx;
          if (m_preset_freq[idx].length() == 0) preset_set(idx);
          else m_gui_act.showDialog(PRESET_CHANGE_DIALOG);
          return true;
        }
      }
      return true;
    }
  };

  private final View.OnClickListener short_click_lstnr = new View.OnClickListener() {
    @Override
    public void onClick(View v) {
      if (v == m_iv_menu) {
        m_gui_act.showDialog(GUI_MENU_DIALOG);
      } else if (v == m_iv_paupla) {
        m_com_api.key_set("audio_state", "Toggle");
      } else if (v == m_iv_stop) {
        m_com_api.key_set("tuner_state", "Toggle");
      } else if (v == m_tv_freq) {
        m_gui_act.showDialog(FREQ_SET_DIALOG);
      } else if (v == m_iv_prev) {
        m_com_api.key_set("tuner_freq", "Down");
      } else if (v == m_iv_next) {
        m_com_api.key_set("tuner_freq", "Up");
      } else if (v == m_iv_volume) {
        AudioManager am = (AudioManager) m_context.getSystemService(Context.AUDIO_SERVICE);
        if (am != null) {
          int vol = am.getStreamVolume(svc_aud.audio_stream);
          am.setStreamVolume(svc_aud.audio_stream, vol, AudioManager.FLAG_SHOW_UI);
        }
      } else if (v == m_iv_output) {
        m_com_api.key_set("audio_output", "Speaker".equals(m_com_api.audio_output) ? "Headset" : "Speaker");
      } else if (v == m_iv_seekdn) {
        m_com_api.key_set("tuner_seek_state", "Down");
      } else if (v == m_iv_seekup) {
        m_com_api.key_set("tuner_seek_state", "Up");
      }
    }
  };

  @Override
  public void gap_gui_clicked(View view) {
    int id = view.getId();
    if (id == R.id.cb_tuner_stereo) {
      m_com_api.key_set("tuner_stereo", ((CheckBox) view).isChecked() ? "Stereo" : "Mono");
    } else if (id == R.id.cb_speaker) {
      m_com_api.key_set("audio_output", ((CheckBox) view).isChecked() ? "Speaker" : "Headset");
    } else if (id == R.id.rb_band_eu) {
      tuner_band_set("EU");
    } else if (id == R.id.rb_band_us) {
      tuner_band_set("US");
    } else if (id == R.id.rb_band_uu) {
      tuner_band_set("UU");
    }
  }

  private void load_prefs() {
    String output = com_uti.prefs_get(m_context, "audio_output", "Headset");
    cb_speaker.setChecked("Speaker".equals(output));
    String stereo = com_uti.prefs_get(m_context, "tuner_stereo", "Stereo");
    cb_tuner_stereo.setChecked(!"Mono".equals(stereo));
  }

  private void tuner_band_set(String band) {
    m_com_api.tuner_band = band;
    com_uti.tnru_band_set(band);
    m_com_api.key_set("tuner_band", band);
  }
}
