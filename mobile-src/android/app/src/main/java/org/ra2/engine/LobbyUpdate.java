package org.ra2.engine;

import android.app.*;
import android.content.*;
import android.content.pm.*;
import android.net.Uri;
import android.os.Build;
import android.provider.Settings;
import java.io.*;
import java.net.URL;
import java.security.MessageDigest;
import java.security.cert.X509Certificate;
import java.util.Arrays;
import javax.net.ssl.HttpsURLConnection;
import org.json.JSONObject;

final class LobbyUpdate {
    private final Activity app;
    private boolean busy, pending;
    LobbyUpdate(Activity a) { app=a; }
    private boolean alive() { return !app.isFinishing() && !app.isDestroyed(); }
    private void error(String message) {
        busy=false;
        if (alive()) new AlertDialog.Builder(app).setTitle("更新未完成").setMessage(message)
            .setPositiveButton("确定",null).show();
    }
    void offer(String raw) {
        if (!alive() || busy) return;
        try {
            JSONObject m=new JSONObject(raw);
            int build=m.getInt("build"), size=m.getInt("size");
            String digest=m.getString("sha256"), version=m.getString("version");
            PackageInfo mine=app.getPackageManager().getPackageInfo(app.getPackageName(), PackageManager.GET_SIGNATURES);
            if (build<=mine.versionCode || size<=0 || size>209715200 || !digest.matches("[a-f0-9]{64}")) return;
            busy=true;
            new AlertDialog.Builder(app).setTitle("可用更新")
                .setMessage("当前版本 "+mine.versionName+"，最新版本 "+version+"。是否下载更新？")
                .setNegativeButton("取消",(d,w)->busy=false).setOnCancelListener(d->busy=false)
                .setPositiveButton("下载",(d,w)->new Thread(()->download(mine,build,size,digest),"LobbyUpdate").start()).show();
        } catch (Exception e) { error("版本信息无效"); }
    }
    private void download(PackageInfo mine,int build,int size,String digest) {
        File tmp=null;
        HttpsURLConnection conn=null;
        try {
            X509Certificate cert=LobbyTls.anchor(app.getAssets());
            conn=(HttpsURLConnection)new URL("https://43.136.101.58:3001/latest.apk").openConnection();
            conn.setSSLSocketFactory(LobbyTls.pinnedContext(cert).getSocketFactory());
            conn.setInstanceFollowRedirects(false);
            conn.setConnectTimeout(8000);
            conn.setReadTimeout(15000);
            if (conn.getResponseCode()!=200 || !cert.equals(conn.getServerCertificates()[0])
                    || conn.getContentLength()!=size) throw new IOException();
            tmp=File.createTempFile("lobby-update-", ".apk",app.getCacheDir());
            MessageDigest hash=MessageDigest.getInstance("SHA-256");
            try(InputStream in=conn.getInputStream(); OutputStream out=new FileOutputStream(tmp)) {
                int n,total=0;
                byte[] buf=new byte[32768];
                while ((n=in.read(buf))!=-1) {
                    total+=n;
                    if (total>size || !alive()) throw new IOException();
                    hash.update(buf,0,n);
                    out.write(buf,0,n);
                }
                if (total!=size) throw new IOException();
            }
            StringBuilder hex=new StringBuilder();
            for(byte v:hash.digest()) hex.append(String.format("%02x",v&255));
            if (!digest.contentEquals(hex)) throw new IOException();
            PackageInfo next=app.getPackageManager().getPackageArchiveInfo(tmp.getPath(),PackageManager.GET_SIGNATURES);
            if (next==null || !mine.packageName.equals(next.packageName) || next.versionCode!=build
                || mine.signatures==null || mine.signatures.length==0 || !Arrays.equals(mine.signatures,next.signatures)
                || !tmp.renameTo(UpdateProvider.file(app))) throw new IOException();
            app.runOnUiThread(()->install(true));
        } catch(Exception e) { app.runOnUiThread(()->error("下载或校验失败，请检查网络和安装包签名。")); }
        finally {
            if (conn!=null) conn.disconnect();
            if (tmp!=null) tmp.delete();
        }
    }
    void resume() { if (pending) install(false); }
    private void install(boolean ask) {
        pending=false;
        busy=false;
        if (!alive()) return;
        try {
            if (Build.VERSION.SDK_INT>=26 && !app.getPackageManager().canRequestPackageInstalls()) {
                if (ask) {
                    pending=true;
                    app.startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:"+app.getPackageName())));
                }
                return;
            }
            app.startActivity(new Intent(Intent.ACTION_VIEW).setDataAndType(UpdateProvider.URI,UpdateProvider.MIME)
                .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION));
        } catch(Exception e) { error("无法打开系统安装器"); }
    }
}
