package org.ra2.engine;

import android.content.Context;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.util.Base64;
import java.nio.charset.StandardCharsets;
import java.security.KeyStore;
import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;

final class LobbyCredentials {
    private static final String ALIAS="ra2.lobby.v1";
    private static SecretKey key() throws Exception {
        KeyStore ks=KeyStore.getInstance("AndroidKeyStore");
        ks.load(null);
        if(ks.containsAlias(ALIAS)) return (SecretKey)ks.getKey(ALIAS,null);
        KeyGenerator kg=KeyGenerator.getInstance("AES","AndroidKeyStore");
        kg.init(new KeyGenParameterSpec.Builder(ALIAS,KeyProperties.PURPOSE_ENCRYPT|KeyProperties.PURPOSE_DECRYPT)
            .setBlockModes(KeyProperties.BLOCK_MODE_GCM).setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build());
        return kg.generateKey();
    }
    static void clear(Context c,String server){
        c.getSharedPreferences(ALIAS,0).edit().remove(server).apply();
    }
    static void save(Context c,String server,String data) throws Exception {
        Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");
        cipher.init(Cipher.ENCRYPT_MODE,key());
        cipher.updateAAD(server.getBytes(StandardCharsets.UTF_8));
        byte[] encrypted=cipher.doFinal(data.getBytes(StandardCharsets.UTF_8));
        c.getSharedPreferences(ALIAS,0).edit().putString(server,
            Base64.encodeToString(cipher.getIV(),Base64.NO_WRAP)+":"+Base64.encodeToString(encrypted,Base64.NO_WRAP)).apply();
    }
    static org.json.JSONObject load(Context c,String server){
        String value=c.getSharedPreferences(ALIAS,0).getString(server,null);
        if(value==null) return null;
        try{
            String[] parts=value.split(":");
            Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");
            cipher.init(Cipher.DECRYPT_MODE,key(),new GCMParameterSpec(128,Base64.decode(parts[0],0)));
            cipher.updateAAD(server.getBytes(StandardCharsets.UTF_8));
            return new org.json.JSONObject(new String(cipher.doFinal(Base64.decode(parts[1],0)),StandardCharsets.UTF_8));
        }catch(Exception e){ clear(c,server); return null; }
    }
}
