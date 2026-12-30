package org.ra2.engine;

import android.content.res.AssetManager;
import android.os.ParcelFileDescriptor;
import android.system.Os;
import android.system.OsConstants;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetSocketAddress;
import java.security.KeyStore;
import java.security.cert.CertificateFactory;
import java.security.cert.X509Certificate;
import javax.net.ssl.SSLContext;
import javax.net.ssl.SSLSocket;
import javax.net.ssl.TrustManagerFactory;

/* JADX INFO: loaded from: classes2.dex */
final class LobbyTls {
    LobbyTls() {
    }

    static SSLContext pinnedContext(X509Certificate anchor) throws Exception {
        anchor.checkValidity();
        KeyStore ks = KeyStore.getInstance(KeyStore.getDefaultType());
        ks.load(null, null);
        ks.setCertificateEntry("lobby", anchor);
        TrustManagerFactory tm = TrustManagerFactory.getInstance(TrustManagerFactory.getDefaultAlgorithm());
        tm.init(ks);
        SSLContext context = SSLContext.getInstance("TLS");
        context.init(null, tm.getTrustManagers(), null);
        return context;
    }

    static X509Certificate anchor(AssetManager a) throws Exception {
        try (InputStream in = a.open("lobby.der")) {
            return (X509Certificate) CertificateFactory.getInstance("X.509").generateCertificate(in);
        }
    }
    static void start(AssetManager assets, int fd, String host, int port) {
        ParcelFileDescriptor local = ParcelFileDescriptor.adoptFd(fd);
        new Thread(() -> {
            try (ParcelFileDescriptor owned = local) {
                X509Certificate cert = anchor(assets);
                try (SSLSocket remote = (SSLSocket)pinnedContext(cert).getSocketFactory().createSocket()) {
                    remote.connect(new InetSocketAddress(host, port), 6000);
                    remote.setSoTimeout(7000);
                    remote.startHandshake();
                    if (!cert.equals(remote.getSession().getPeerCertificates()[0])) return;
                    remote.setSoTimeout(65000);
                    ParcelFileDescriptor input = ParcelFileDescriptor.dup(owned.getFileDescriptor());
                    new Thread(() -> {
                        try (InputStream in = new ParcelFileDescriptor.AutoCloseInputStream(input)) {
                            copy(in, remote.getOutputStream());
                        } catch (IOException ignored) {
                        } finally {
                            try { remote.close(); } catch (IOException ignored) {}
                        }
                    }, "LobbyUpload").start();
                    try {
                        copy(remote.getInputStream(), new FileOutputStream(owned.getFileDescriptor()));
                    } finally {
                        Os.shutdown(owned.getFileDescriptor(), OsConstants.SHUT_RDWR);
                    }
                }
            } catch (Exception e) { android.util.Log.w("LobbyTLS","Connection ended",e); }
        }, "LobbyTLS").start();
    }
    private static void copy(InputStream in, OutputStream out) throws IOException {
        byte[] b = new byte[16384];
        int n;
        while ((n=in.read(b))!=-1) out.write(b,0,n);
    }
}
