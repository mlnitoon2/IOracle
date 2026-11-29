package com.bigbluebubble.ioracle;

import android.app.Activity;
import android.os.Bundle;
import android.opengl.GLSurfaceView;
import android.widget.TextView;
import java.io.*;
import java.util.UUID;
import org.hydralegacy.net.HttpTransport;
import java.nio.charset.StandardCharsets;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public final class OracleActivity extends Activity {
    static { System.loadLibrary("ioracle"); }
    private GLSurfaceView surface;
    private static native String nativeStart(String root);
    private static native void nativeDraw(int width, int height);
    private static native String[] nativeLoginRequest(String device);
    private static native int nativeLoginReply(boolean ok, String xml);
    private static native String[] nativeQuestionsRequest();
    private static native int nativeQuestionsReply(byte[] xml);
    private static native String[] nativeStoreRequest();
    private static native boolean nativeStoreReply(byte[] data);
    private static native String[][] nativeQuestionRows();
    private static native String[] nativePredictionRequest(int question,int answer,String device,int survey);
    private static native String[] nativeAnswersRequest(int[] questions);
    private static native String[][] nativeAnswerRows(byte[] xml);
    private static native boolean nativeShowQuestion(int id,int answer);
    private static native int nativeMenuTouch(float x,float y,int phase);
    private String[] selectedQuestion;
    private int selectedAnswer=-1;
    private static native long nativeRestorePopulation(int[] history);
    private volatile long population;
    private OracleDatabase database;
    private boolean connected;
    private String deviceId;
    private boolean connecting;
    private void connect() {
        if (connecting) return;
        connecting = true;
        android.content.SharedPreferences prefs = getSharedPreferences("oracle", MODE_PRIVATE);
        String device = prefs.getString("device", null);
        if (device == null) {
            device = UUID.randomUUID().toString();
            prefs.edit().putString("device",device).apply();
        }
        final String id = device;
        deviceId=id;
        new Thread(() -> {
            String status;
            try {
                String[] request = nativeLoginRequest(id);
                HttpTransport.Response response = HttpTransport.request(request[0],request[1],1024*1024);
                int state = nativeLoginReply(response.status==200,response.text());
                if (state == 1) {
                    String[] q = nativeQuestionsRequest();
                    HttpTransport.Response questions = HttpTransport.request(q[0],q[1],4*1024*1024);
                    if (questions.status!=200) throw new IOException("Questions HTTP "+questions.status);
                    int count = nativeQuestionsReply(questions.body);
                    if (count<0) throw new IOException("Invalid question XML");
                    database.questions(nativeQuestionRows());
                    population=nativeRestorePopulation(database.populationRows());
                    status = "Connected — "+count+" active questions";
                    try {
                        String[] store = nativeStoreRequest();
                        HttpTransport.Response catalog = HttpTransport.request(store[0],store[1],4*1024*1024);
                        if (catalog.status != 200 || !nativeStoreReply(catalog.body))
                            android.util.Log.w("IOracle","Store refresh unavailable; keeping packaged catalog");
                    } catch (IOException ex) {
                        android.util.Log.w("IOracle","Store refresh unavailable",ex);
                    }
                } else status = state==2 ? "Server requires another version" : "Connection failed";
            } catch (Exception ex) {
                nativeLoginReply(false,"");
                status = "Connection failed: "+ex.getMessage();
            }
            final String result = status;
            runOnUiThread(() -> {
                connecting=false;
                connected=result.startsWith("Connected —");
                if (!isFinishing() && !isDestroyed())
                    android.widget.Toast.makeText(this,result,android.widget.Toast.LENGTH_LONG).show();
            });
        },"OracleNetwork").start();
    }

    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        database=new OracleDatabase(getApplicationContext());
        try {
            File root = new File(getFilesDir(), "data");
            extractAssets(root);
            new File(getFilesDir(), "save").mkdirs();
            surface = new GLSurfaceView(this);
            surface.setEGLContextClientVersion(1);
            surface.setPreserveEGLContextOnPause(true);
            surface.setRenderer(new GLSurfaceView.Renderer() {
                private int width, height;
                @Override public void onSurfaceCreated(GL10 gl, EGLConfig config) {
                    String error = nativeStart(root.getAbsolutePath());
                    if (error != null) runOnUiThread(() -> showError(error));
                }
                @Override public void onSurfaceChanged(GL10 gl, int w, int h) {
                    width = w; height = h;
                }
                @Override public void onDrawFrame(GL10 gl) { nativeDraw(width, height); }
            });
            surface.setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
            // Keep the original 320x480 / 640x960 design space. The surface
            // itself is fitted, so existing touch coordinates stay accurate.
            android.widget.FrameLayout viewport=new android.widget.FrameLayout(this);
            viewport.setBackgroundColor(android.graphics.Color.BLACK);
            android.widget.FrameLayout.LayoutParams fit=new android.widget.FrameLayout.LayoutParams(1,1,android.view.Gravity.CENTER);
            viewport.addView(surface,fit);
            viewport.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob)->{
                int w=r-l,h=b-t;
                if(w<=0 || h<=0)return;
                int fittedW=Math.min(w,(int)((long)h*2/3));
                int fittedH=(int)((long)fittedW*3/2);
                if(fit.width!=fittedW || fit.height!=fittedH){
                    fit.width=fittedW;fit.height=fittedH;
                    surface.setLayoutParams(fit);
                }
            });
            setContentView(viewport);
            surface.setOnTouchListener((v,event)->{
                int action=event.getActionMasked();
                if(!connected){if(action==android.view.MotionEvent.ACTION_UP)connect();return true;}
                int phase=action==android.view.MotionEvent.ACTION_DOWN?0:
                    action==android.view.MotionEvent.ACTION_UP?1:
                    action==android.view.MotionEvent.ACTION_CANCEL?2:-1;
                if(phase<0 || v.getWidth()==0 || v.getHeight()==0)return true;
                float x=event.getX()*640f/v.getWidth(),y=event.getY()*960f/v.getHeight();
                surface.queueEvent(()->{
                    int result=nativeMenuTouch(x,y,phase);
                    if(phase!=1)return;
                    runOnUiThread(()->{
                        if(isFinishing()||isDestroyed())return;
                        if(result==-3){selectedQuestion=null;showGameMenu();}
                        else if(result==-2)selectedQuestion=null;
                        else if(result<=-11 && result>=-15 && selectedQuestion!=null && selectedAnswer>=0){
                            predict(Integer.parseInt(selectedQuestion[0]),selectedAnswer,-10-result);
                        }else if(result>=0 && selectedQuestion!=null){
                            String[] row=selectedQuestion;
                            int qid=Integer.parseInt(row[0]);
                            selectedAnswer=result;
                            surface.queueEvent(()->{
                                if(!nativeShowQuestion(qid,result))runOnUiThread(()->{
                                    if(isFinishing()||isDestroyed())return;
                                    new android.app.AlertDialog.Builder(this).setTitle("What would you like to wager?")
                                        .setItems(new String[]{"1 follower","2 followers","3 followers","4 followers","5 followers"},(d,i)->predict(qid,result,i+1)).show();
                                });
                            });
                        }
                    });
                });
                return true;
            });
            connect();
        } catch (IOException ex) { showError(ex.toString()); }
    }

    private void showGameMenu() {
        new android.app.AlertDialog.Builder(this).setTitle("I, Oracle — "+Math.max(0,population)+" followers")
            .setItems(new String[]{"Active questions","My predictions","Refresh questions"},(d,i)->{
                if(i==0)showQuestions();else if(i==1)refreshAnswers();else connect();
            }).show();
    }
    private void showQuestions() {
        String[][] rows=nativeQuestionRows();
        if(rows==null || rows.length==0) {
            new android.app.AlertDialog.Builder(this).setMessage("No active questions. Refresh after publishing one on the server.").setPositiveButton("OK",null).show();
            return;
        }
        String[] labels=new String[rows.length];
        for(int i=0;i<rows.length;i++)labels[i]=rows[i][1];
        new android.app.AlertDialog.Builder(this).setTitle("Active questions")
            .setItems(labels,(d,i)->showQuestion(rows[i])).show();
    }
    private void showQuestion(String[] row) {
        int qid=Integer.parseInt(row[0]);
        String[] choices=new String[(row.length-5)/2];
        for(int i=0;i<choices.length;i++)choices[i]=row[6+i*2];
        Integer previous=database.prediction(qid);
        if(previous!=null) {
            new android.app.AlertDialog.Builder(this).setTitle(row[1]).setMessage("You have already made a prediction. View My predictions for results.").setPositiveButton("OK",null).show();
            return;
        }
        selectedQuestion=row;
        surface.queueEvent(()->{
            boolean opened=nativeShowQuestion(qid,-1);
            if(!opened)runOnUiThread(()->{
                selectedQuestion=null;
                if(isFinishing()||isDestroyed())return;
                new android.app.AlertDialog.Builder(this).setTitle(row[1]).setItems(choices,(d,i)->{
                    int aid=Integer.parseInt(row[5+i*2]);
                    new android.app.AlertDialog.Builder(this).setTitle("What would you like to wager?")
                        .setItems(new String[]{"1 follower","2 followers","3 followers","4 followers","5 followers"},(confirm,which)->predict(qid,aid,which+1)).show();
                }).show();
            });
        });
    }
    private void notifyUser(String message) {
        runOnUiThread(()->{if(!isFinishing()&&!isDestroyed())android.widget.Toast.makeText(this,message,android.widget.Toast.LENGTH_LONG).show();});
    }
    private void predict(int qid,int aid,int wager) {
        if(connecting)return;
        connecting=true;
        new Thread(()->{
            try {
                String[] req=nativePredictionRequest(qid,aid,deviceId,0);
                if(req==null)throw new IOException("Question expired; refresh questions");
                HttpTransport.Response response=HttpTransport.request(req[0],req[1],1024*1024);
                if(response.status!=200)throw new IOException("Prediction HTTP "+response.status);
                database.predict(qid,aid,0,wager);
                population=nativeRestorePopulation(database.populationRows());
                surface.queueEvent(()->nativeShowQuestion(0,-1));
                runOnUiThread(()->selectedQuestion=null);
                notifyUser("Prediction submitted — "+wager+" follower wager");
            }catch(Exception e){notifyUser("Prediction failed: "+e.getMessage());}
            finally{runOnUiThread(()->connecting=false);}
        },"OraclePrediction").start();
    }
    private void refreshAnswers() {
        if(connecting)return;
        connecting=true;
        new Thread(()->{
            try {
                int[] ids=database.unanswered();
                if(ids.length>0) {
                    String[] req=nativeAnswersRequest(ids);
                    HttpTransport.Response response=HttpTransport.request(req[0],req[1],4*1024*1024);
                    if(response.status!=200)throw new IOException("Answers HTTP "+response.status);
                    String[][] rows=nativeAnswerRows(response.body);
                    if(rows==null)throw new IOException("Invalid answer XML");
                    database.answers(rows);
                }
                population=nativeRestorePopulation(database.populationRows());
                String[] results=database.results();
                runOnUiThread(()->{
                    if(isFinishing()||isDestroyed())return;
                    android.app.AlertDialog.Builder builder=new android.app.AlertDialog.Builder(this) .setTitle("My predictions — "+Math.max(0,population)+" followers").setPositiveButton("OK",null);
                    if(results.length==0)builder.setMessage("No predictions yet.");else builder.setItems(results,null);
                    builder.show();
                });
            }catch(Exception e){notifyUser("Result refresh failed: "+e.getMessage());}
            finally{runOnUiThread(()->connecting=false);}
        },"OracleAnswers").start();
    }

    private void showError(String message) {
        TextView text = new TextView(this);
        text.setPadding(24,24,24,24);
        text.setText("I, Oracle startup failed:\n" + message);
        setContentView(text);
    }

    private void extractAssets(File root) throws IOException {
        root.mkdirs();
        try (BufferedReader manifest = new BufferedReader(new InputStreamReader(
                getAssets().open("ioracle-assets.txt"), StandardCharsets.UTF_8))) {
            String fingerprint = manifest.readLine();
            if (fingerprint == null) throw new IOException("Empty asset manifest");
            File stamp = new File(root, ".version");
            if (stamp.isFile()) {
                try (BufferedReader old = new BufferedReader(new FileReader(stamp))) {
                    if (fingerprint.equals(old.readLine())) return;
                }
                if (!stamp.delete()) throw new IOException("Could not invalidate asset cache");
            }
            String name;
            while ((name = manifest.readLine()) != null) {
                File out = new File(root, name);
                if (!out.getCanonicalPath().startsWith(root.getCanonicalPath()+File.separator))
                    throw new IOException("Invalid asset name");
                out.getParentFile().mkdirs();
                try (InputStream in = getAssets().open("data/" + name);
                     OutputStream target = new FileOutputStream(out)) {
                    byte[] buffer = new byte[32768];
                    int size;
                    while ((size = in.read(buffer)) != -1) target.write(buffer, 0, size);
                }
            }
            try (Writer writer = new FileWriter(stamp)) { writer.write(fingerprint); }
        }
    }

    @Override protected void onPause() {
        super.onPause(); if (surface != null) surface.onPause();
    }
    @Override protected void onResume() {
        super.onResume(); if (surface != null) surface.onResume();
    }
}
