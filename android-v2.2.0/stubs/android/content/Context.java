package android.content;
import java.io.File;
public abstract class Context {
    public abstract File[] getExternalMediaDirs();
    public abstract File getExternalFilesDir(String type);
    public abstract File getFilesDir();
}
