package org.godotengine.plugin.notifications;

import android.app.AlarmManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.os.Build;
import org.godotengine.godot.Godot;
import org.godotengine.godot.plugin.GodotPlugin;
import org.godotengine.godot.plugin.UsedByGodot;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import java.util.ArrayList;
import java.util.Iterator;
import java.util.List;

public final class GodotNotificationsPlugin extends GodotPlugin {
    private static final String PREFS = "godot_notifications_schedules";
    private static final String KEY_ITEMS = "items";

    public GodotNotificationsPlugin(Godot godot) { super(godot); }

    @Override public String getPluginName() { return "GodotNotifications"; }

    @UsedByGodot
    public boolean scheduleNotification(String json) {
        try {
            JSONObject item = new JSONObject(json);
            String id = item.optString("id", "");
            if (id.isEmpty()) return false;
            long when = item.optLong("timestamp", 0L) * 1000L;
            if (when <= System.currentTimeMillis()) return false;
            Context context = getActivity().getApplicationContext();
            saveItem(id, item);
            setAlarm(context, id, item, when);
            return true;
        } catch (JSONException e) {
            android.util.Log.e("GodotNotifications", "Invalid schedule JSON", e);
            return false;
        }
    }

    @UsedByGodot
    public boolean cancelScheduledNotification(String id) {
        Context context = getActivity().getApplicationContext();
        AlarmManager alarms = (AlarmManager) context.getSystemService(Context.ALARM_SERVICE);
        PendingIntent pi = pendingIntent(context, id, null);
        if (alarms != null) alarms.cancel(pi);
        pi.cancel();
        JSONObject all = readItems(context);
        all.remove(id);
        writeItems(context, all);
        return true;
    }

    @UsedByGodot
    public void cancelAllScheduledNotifications() {
        Context context = getActivity().getApplicationContext();
        JSONObject all = readItems(context);
        Iterator<String> keys = all.keys();
        List<String> ids = new ArrayList<>();
        while (keys.hasNext()) ids.add(keys.next());
        for (String id : ids) cancelScheduledNotification(id);
    }

    @UsedByGodot
    public String getPendingNotifications() { return readItems(getActivity().getApplicationContext()).toString(); }

    static void setAlarm(Context context, String id, JSONObject item, long when) {
        AlarmManager alarms = (AlarmManager) context.getSystemService(Context.ALARM_SERVICE);
        if (alarms == null) return;
        PendingIntent pi = pendingIntent(context, id, item);
        if (Build.VERSION.SDK_INT >= 23) {
            if (Build.VERSION.SDK_INT < 31 || alarms.canScheduleExactAlarms()) {
                alarms.setExactAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, when, pi);
            } else {
                alarms.setAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, when, pi);
            }
        } else {
            alarms.set(AlarmManager.RTC_WAKEUP, when, pi);
        }
    }

    static PendingIntent pendingIntent(Context context, String id, JSONObject item) {
        Intent intent = new Intent(context, NotificationReceiver.class);
        intent.setAction("org.godotengine.plugin.notifications.SHOW." + id);
        intent.putExtra("notification_id", id);
        if (item != null) intent.putExtra("notification_json", item.toString());
        int flags = PendingIntent.FLAG_UPDATE_CURRENT;
        if (Build.VERSION.SDK_INT >= 23) flags |= PendingIntent.FLAG_IMMUTABLE;
        return PendingIntent.getBroadcast(context, id.hashCode(), intent, flags);
    }

    static JSONObject readItems(Context context) {
        String raw = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).getString(KEY_ITEMS, "{}");
        try { return new JSONObject(raw); } catch (JSONException e) { return new JSONObject(); }
    }
    static void writeItems(Context context, JSONObject items) {
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().putString(KEY_ITEMS, items.toString()).apply();
    }
    private void saveItem(String id, JSONObject item) {
        Context context = getActivity().getApplicationContext();
        JSONObject all = readItems(context);
        all.remove(id);
        try { all.put(id, item); } catch (JSONException ignored) { }
        writeItems(context, all);
    }
}
