package berlin.yuna.podlord;

import android.content.Context;
import android.content.SharedPreferences;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.util.Base64;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.security.GeneralSecurityException;
import java.security.KeyStore;
import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;

/** App-private ciphertext with its AES key held by Android Keystore. */
public final class CredentialVault {
    private static final String KEY_ALIAS = "podlord-profile-vault-v1";
    private static final String STORE = "podlord-credentials-v1";

    private CredentialVault() {}

    private static SecretKey key(final boolean create) throws GeneralSecurityException, IOException {
        final KeyStore store = KeyStore.getInstance("AndroidKeyStore");
        store.load(null);
        final SecretKey existing = (SecretKey) store.getKey(KEY_ALIAS, null);
        if (existing != null || !create) return existing;
        final KeyGenerator generator = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore");
        generator.init(new KeyGenParameterSpec.Builder(KEY_ALIAS,
            KeyProperties.PURPOSE_ENCRYPT | KeyProperties.PURPOSE_DECRYPT)
            .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
            .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
            .setKeySize(256).build());
        return generator.generateKey();
    }

    private static SharedPreferences preferences(final Context context) {
        return context.getSharedPreferences(STORE, Context.MODE_PRIVATE);
    }

    /** Returns missing, error, or found: followed by the secret's base64 bytes. */
    public static String read(final Context context, final String name) {
        try {
            final String encoded = preferences(context).getString(name, null);
            if (encoded == null) return "missing";
            final byte[] blob = Base64.decode(encoded, Base64.NO_WRAP);
            if (blob.length < 13) return "error";
            final ByteBuffer buffer = ByteBuffer.wrap(blob);
            final int ivLength = buffer.get() & 0xff;
            if (ivLength != 12 || buffer.remaining() < ivLength + 16) return "error";
            final byte[] iv = new byte[ivLength];
            buffer.get(iv);
            final byte[] ciphertext = new byte[buffer.remaining()];
            buffer.get(ciphertext);
            final SecretKey secret = key(false);
            if (secret == null) return "error";
            final Cipher cipher = Cipher.getInstance("AES/GCM/NoPadding");
            cipher.init(Cipher.DECRYPT_MODE, secret, new GCMParameterSpec(128, iv));
            return "found:" + Base64.encodeToString(cipher.doFinal(ciphertext), Base64.NO_WRAP);
        } catch (final GeneralSecurityException | IOException | RuntimeException failure) {
            return "error";
        }
    }

    public static boolean write(final Context context, final String name, final String encoded) {
        try {
            final byte[] plain = Base64.decode(encoded, Base64.NO_WRAP);
            final Cipher cipher = Cipher.getInstance("AES/GCM/NoPadding");
            cipher.init(Cipher.ENCRYPT_MODE, key(true));
            final byte[] iv = cipher.getIV();
            final byte[] ciphertext = cipher.doFinal(plain);
            final ByteBuffer blob = ByteBuffer.allocate(1 + iv.length + ciphertext.length);
            blob.put((byte) iv.length).put(iv).put(ciphertext);
            return preferences(context).edit().putString(name,
                Base64.encodeToString(blob.array(), Base64.NO_WRAP)).commit();
        } catch (final GeneralSecurityException | IOException | RuntimeException failure) {
            return false;
        }
    }

    public static boolean remove(final Context context, final String name) {
        return preferences(context).edit().remove(name).commit();
    }
}
