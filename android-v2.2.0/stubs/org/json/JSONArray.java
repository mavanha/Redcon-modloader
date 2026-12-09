package org.json;
public class JSONArray {
    public int length() { return 0; }
    public JSONObject optJSONObject(int index) { return null; }
    public String optString(int index, String fallback) { return fallback; }
    public Object opt(int index) { return null; }
}
