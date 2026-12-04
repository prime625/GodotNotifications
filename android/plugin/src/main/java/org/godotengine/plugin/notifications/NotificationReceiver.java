package org.godotengine.plugin.notifications;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.os.Build;
import org.json.JSONException;
import org.json.JSONObject;

public final class NotificationReceiver extends BroadcastReceiver {
    @Override public void onReceive(Context context, Intent intent) {
        String id = intent.getStringExtra("notification_id");
        String raw = intent.getStringExtra("notification_json");
        if (id == null || raw == null) {
            if (id != null) raw = GodotNotificationsPlugin.readItems(context).optJSONObject(id) == null ? null : GodotNotificationsPlugin.readItems(context).optJSONObject(id).toString();
        }
        if (id == null || raw == null) return;
        try {
            JSONObject data = new JSONObject(raw);
            show(context, id, data);
            String repeat = data.optString("repeat", "none");
            if ("daily".equals(repeat) || "weekly".equals(repeat)) {
                long interval = "daily".equals(repeat) ? 86400000L : 604800000L;
                long next = System.currentTimeMillis() + interval;
                GodotNotificationsPlugin.setAlarm(context, id, data, next);
            } else {
                android.content.SharedPreferences prefs = context.getSharedPreferences("godot_notifications_schedules", Context.MODE_PRIVATE);
                JSONObject all = GodotNotificationsPlugin.readItems(context);
                all.remove(id);
                GodotNotificationsPlugin.writeItems(context, all);
            }
        } catch (JSONException e) { android.util.Log.e("GodotNotifications", "Bad notification payload", e); }
    }

    static void show(Context context, String id, JSONObject data) {
        String channel = data.optString("channel", "godot_notifications");
        String channelName = data.optString("channel_name", "Notifications");
        NotificationManager manager = (NotificationManager) context.getSystemService(Context.NOTIFICATION_SERVICE);
        if (manager == null) return;
        if (Build.VERSION.SDK_INT >= 26) manager.createNotificationChannel(new NotificationChannel(channel, channelName, NotificationManager.IMPORTANCE_DEFAULT));
        Notification.Builder builder = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(context, channel) : new Notification.Builder(context);
        builder.setContentTitle(data.optString("title", "Notification"))
                .setContentText(data.optString("body", ""))
                .setSmallIcon(17301651)
                .setAutoCancel(data.optBoolean("auto_cancel", true));
        manager.notify(id.hashCode(), builder.build());
    }
}