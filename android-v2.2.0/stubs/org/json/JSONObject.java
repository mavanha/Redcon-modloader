package org.json;
public class JSONObject {
    public JSONObject(String json) throws Exception {}
    public boolean has(String name) { return false; }
    public boolean isNull(String name) { return false; }
    public String optString(String name, String fallback) { return fallback; }
    public String optString(String name) { return ""; }
    public int optInt(String name, int fallback) { return fallback; }
    public int optInt(String name) { return 0; }
    public double optDouble(String name, double fallback) { return fallback; }
    public boolean optBoolean(String name, boolean fallback) { return fallback; }
    public Object opt(String name) { return null; }
    public JSONArray optJSONArray(String name) { return null; }
}
