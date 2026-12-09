import com.android.apksig.ApkSigner;
import java.io.File;
import java.io.FileInputStream;
import java.security.KeyStore;
import java.security.PrivateKey;
import java.security.cert.Certificate;
import java.security.cert.X509Certificate;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class SignApk {
    public static void main(String[] args) throws Exception {
        if (args.length < 6) {
            System.err.println("Usage: SignApk <in.apk> <out.apk> <keystore> <storePass> <alias> <keyPass>");
            System.exit(1);
        }
        File inApk = new File(args[0]);
        File outApk = new File(args[1]);
        File ksFile = new File(args[2]);
        char[] storePass = args[3].toCharArray();
        String alias = args[4];
        char[] keyPass = args[5].toCharArray();

        KeyStore ks = KeyStore.getInstance(KeyStore.getDefaultType());
        try (FileInputStream fis = new FileInputStream(ksFile)) {
            ks.load(fis, storePass);
        }
        PrivateKey key = (PrivateKey) ks.getKey(alias, keyPass);
        Certificate[] chain = ks.getCertificateChain(alias);
        List<X509Certificate> certs = new ArrayList<>();
        for (Certificate c : chain) {
            certs.add((X509Certificate) c);
        }

        ApkSigner.SignerConfig signerConfig =
            new ApkSigner.SignerConfig.Builder("MODLOADER", key, certs).build();

        ApkSigner signer = new ApkSigner.Builder(Collections.singletonList(signerConfig))
            .setInputApk(inApk)
            .setOutputApk(outApk)
            .setV1SigningEnabled(true)
            .setV2SigningEnabled(true)
            .setV3SigningEnabled(true)
            .setMinSdkVersion(21)
            .build();
        signer.sign();
        System.out.println("Signed APK cleanly (v1+v2+v3): " + outApk.getAbsolutePath());
    }
}
