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
    private boolean libraryLoaded;
    private GLSurfaceView surface;
    private static native void nativeCameraZoom(float factor);
    private float pinchDistance=0;
    private boolean pinching=false;
    private static native String nativeStart(String root);
    private static native void nativeDraw(int width, int height);
    private static native String[] nativeLoginRequest(String device);
    private static native int nativeLoginReply(boolean ok, String xml);
    private static native String[] nativeQuestionsRequest();
    private static native int nativeQuestionsReply(byte[] xml);
    private static native String[] nativeStoreRequest();
    private static native boolean nativeStoreReply(byte[] data);
    private static native String[][] nativeQuestionRows();
    private static native String[] nativePredictionRequest(int question,int answer,String device,int survey,boolean retry);
    private static native String[] nativeAnswersRequest(int[] questions);
    private static native String[][] nativeAnswerRows(byte[] xml);
    private static native boolean nativeShowQuestion(int id,int answer);
    private static native int nativeQuestionCost();
    private static native int nativeLifelinePrice(int id);
    private static native String[][] nativePlantStats(int index);
    private static native boolean nativeShowHintQuestion(int id,boolean survey,String[] labels);
    private static native boolean nativeShowSurveyChart(String title,String[] labels,int[] percents);
    private String[] lifelineQuestion;
    private int lifelineID=-1,surveyChartID=-1;
    private static native String[][] nativeFollowerStory();
    private static native boolean nativeShowSurveyPrediction(int id);
    private static native int nativeMenuTouch(float x,float y,int phase,int width,int height,boolean placing);
    private static native String[][] nativePlantCatalog();
    private static native boolean nativeRestorePlants(long[] state,String terrain);
    private static native void nativeEditorMode(int mode);
    private static native String nativeTerrainState();
    private static native boolean nativeRestoreTerrain(String terrain);
    private static native String nativeEditTerrain(int cell);
    private android.widget.FrameLayout gameLayout;
    private android.widget.LinearLayout editorToolbar;
    private int editorMode=1;
    private boolean editorLocked;
    private static native long[] nativePlantAction(int type,int x,int y,long balance);
    private volatile boolean plantSaveReady;
    private int plantToPlace=-1,plantPrice=0;
    private static native void nativeSetPlacement(int type);
    private static native int nativeQuestionAt(int index);
    private static native int nativeResultAt(int index);
    private static native void nativeResolveAnimation(int id,boolean correct);
    private int resolutionID=-1;
    private final java.util.Map<String,Integer> sounds=new java.util.HashMap<>();
    private android.media.SoundPool soundPool;
    private android.media.MediaPlayer music;
    private volatile boolean tutorialSeen,tutorialScheduled;
    private int tutorialStage=0;
    private volatile boolean waitingForFirstQuestion,firstWagerPending;
    private volatile int eligibleQuestions;
    private static native int nativeBeginWorld(int gate);
    private static native void nativeStartSpawning(boolean firstOnly);
    private static native boolean nativeFirstQuestionVisible();
    private volatile boolean musicEnabled=true,soundEnabled=true;
    private static native boolean nativeIsReady();
    private static native void nativeRubyBalance(long amount);
    private static native boolean nativeShowPanel(String title,String[] labels,int[] ids,String art);
    private int shopPage,questionPage,resultPage,selectedCell;
    private int selectedPlant=-1;
    private String[][] listedQuestions;
    private String[] displayedResults;
    private String resultTitle;
    private String[][] shopRows;
    private String[] selectedQuestion;
    private int selectedAnswer=-1;
    private static native long nativeRestorePopulation(int[] history);
    private static native void nativePopulationPath(String path);
    private static native void nativeSavePopulation();
    private volatile long population;
    private OracleDatabase database;
    private volatile boolean connected;
    private String deviceId;
    private volatile boolean connecting;
    private volatile boolean renderReady;
    private volatile boolean nativeInitialized;
    private boolean initialConnectionStarted;
    private boolean inputPending;
    private long lastMoveTime;
    private final java.util.concurrent.atomic.AtomicBoolean moveQueued=new java.util.concurrent.atomic.AtomicBoolean();
    private boolean renderingActive;
    private final android.os.Handler frameHandler=new android.os.Handler(android.os.Looper.getMainLooper());
    private final Runnable renderPump=new Runnable(){
        @Override public void run(){
            if(!renderingActive || surface==null || isFinishing() || isDestroyed())return;
            surface.requestRender();
            frameHandler.postDelayed(this,33);
        }
    };
    private static native String[] nativeAuxRequest(int kind,String device,String[] fields);
    private static native String[][] nativeAuxReply(int kind,byte[] xml);
    private volatile long rubies;
    private final android.os.Handler pollHandler=new android.os.Handler(android.os.Looper.getMainLooper());
    private volatile long nextSettings=0,nextFullPoll=0;
    private final Runnable pollTask=new Runnable(){
        @Override public void run(){
            if(isFinishing()||isDestroyed())return;
            long now=android.os.SystemClock.elapsedRealtime();
            if(connected&&!connecting){
                if(now>=nextFullPoll)connect();
                else if(now>=nextSettings){
                    connecting=true;
                    new Thread(()->{
                        try{aux(0,null);nextSettings=android.os.SystemClock.elapsedRealtime()+600000;}
                        catch(Exception e){android.util.Log.w("IOracle","Settings poll failed",e);}
                        finally{runOnUiThread(()->connecting=false);}
                    },"OracleSettings").start();
                }
            }
            pollHandler.postDelayed(this,30000);
        }
    };
    private String[][] aux(int kind,String[] fields) throws IOException {
        String[] request=nativeAuxRequest(kind,deviceId,fields);
        if(request==null)throw new IOException("Invalid server request");
        HttpTransport.Response response=HttpTransport.request(request[0],request[1],4*1024*1024);
        if(response.status!=200)throw new IOException("Server HTTP "+response.status);
        if(kind==3)return new String[0][];
        String[][] rows=nativeAuxReply(kind,response.body);
        if(rows==null)throw new IOException("Invalid server response");
        return rows;
    }
    private void sendPendingPrediction(int qid,int aid,int survey,boolean retry) throws IOException {
        String[] req=nativePredictionRequest(qid,aid,deviceId,survey,retry);
        if(req==null)throw new IOException("Invalid prediction request");
        HttpTransport.Response response=HttpTransport.request(req[0],req[1],1024*1024);
        if(response.status==200){database.confirmPrediction(qid,survey);return;}
        if(response.status==400||response.status==409)database.rejectPrediction(qid,survey);
        throw new IOException("Prediction HTTP "+response.status);
    }
    private void retryPendingPredictions() {
        for(int[] row:database.pendingPredictions()){
            try{sendPendingPrediction(row[0],row[1],row[2],true);}
            catch(Exception ex){android.util.Log.w("IOracle","Prediction reconciliation",ex);}
        }
    }
    private void submitPrediction(int qid,int aid,int survey,int wager) throws IOException {
        for(int[] row:database.pendingPredictions())
            if(row[0]==qid&&row[2]==survey){
                if(row[1]!=aid||row[3]!=wager)throw new IOException("A prediction is awaiting confirmation");
                sendPendingPrediction(qid,aid,survey,true);
                return;
            }
        if(nativePredictionRequest(qid,aid,deviceId,survey,false)==null)
            throw new IOException("Question expired");
        database.stagePrediction(qid,aid,survey,wager);
        // Journaled requests can retry after expiry, but the server still
        // refuses new submissions after expiry.
        sendPendingPrediction(qid,aid,survey,true);
    }
    private void downloadAnswers() throws IOException {
        int[] ids=database.unanswered();
        // The replacement server limits each form to 2048 fields. Keep
        // the original request format but send bounded independent batches.
        for(int offset=0;offset<ids.length;offset+=512){
            int[] batch=java.util.Arrays.copyOfRange(ids,offset,Math.min(ids.length,offset+512));
            String[] request=nativeAnswersRequest(batch);
            HttpTransport.Response response=HttpTransport.request(request[0],request[1],4*1024*1024);
            if(response.status!=200)throw new IOException("Answers HTTP "+response.status);
            String[][] rows=nativeAnswerRows(response.body);
            if(rows==null)throw new IOException("Invalid answer XML");
            database.answers(rows);
        }
    }
    private long restorePopulation() throws IOException {
        long count=nativeRestorePopulation(database.populationRows());
        if(count<0)throw new IOException("Population save or prediction history could not be restored");
        return count;
    }
    private void connect() {
        if (connecting || !nativeInitialized || isFinishing() || isDestroyed()) return;
        connecting = true;
        android.content.SharedPreferences prefs = getSharedPreferences("oracle", MODE_PRIVATE);
        String device = prefs.getString("device", null);
        if (device == null) {
            // Preserve existing UUIDs. A fresh install uses the OS's
            // app-signing-key-scoped Android ID, stable across reinstall with
            // the same signer/device/user on Android 8+.
            String stable=android.provider.Settings.Secure.getString(getContentResolver(),android.provider.Settings.Secure.ANDROID_ID);
            device=(stable!=null&&!stable.isEmpty()&&!stable.equals("9774d56d682e549c"))
                ?"android-"+stable:UUID.randomUUID().toString();
            if(!prefs.edit().putString("device",device).commit()){
                connecting=false;notifyUser("Could not save account identity.");return;
            }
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
                    retryPendingPredictions();
                    creditClaimRubies();
                    population=restorePopulation();
                    status = "Connected — "+count+" active questions";
                    try{aux(0,null);}catch(Exception ex){android.util.Log.w("IOracle","Settings refresh",ex);}
                    try{aux(1,null);}catch(Exception ex){android.util.Log.w("IOracle","Plant refresh",ex);}
                    try{downloadAnswers();creditClaimRubies();population=restorePopulation();}
                    catch(Exception ex){android.util.Log.w("IOracle","Answer refresh",ex);}
                    try {
                        String[] store = nativeStoreRequest();
                        HttpTransport.Response catalog = HttpTransport.request(store[0],store[1],4*1024*1024);
                        if (catalog.status != 200 || !nativeStoreReply(catalog.body))
                            android.util.Log.w("IOracle","Store refresh unavailable; keeping packaged catalog");
                    } catch (IOException ex) {
                        android.util.Log.w("IOracle","Store refresh unavailable",ex);
                    }
                    eligibleQuestions=nativeBeginWorld(waitingForFirstQuestion||firstWagerPending?2:tutorialSeen?0:1);
                    if(eligibleQuestions<0)throw new IOException("World initialization failed");
                    status="Connected — "+eligibleQuestions+" unanswered questions";
                } else status = state==2 ? "Server requires another version" : "Connection failed";
            } catch (Exception ex) {
                nativeLoginReply(false,"");
                status = "Connection failed: "+ex.getMessage();
            }
            final String result = status;
            runOnUiThread(() -> {
                connecting=false;
                connected=result.startsWith("Connected —");
                if(connected){long now=android.os.SystemClock.elapsedRealtime();nextSettings=now+600000;nextFullPoll=now+((eligibleQuestions==0||database.pendingPredictions().length>0)?30000:21600000L);}
                if (!connected && !isFinishing() && !isDestroyed())
                    android.widget.Toast.makeText(this,result,android.widget.Toast.LENGTH_LONG).show();
            });
        },"OracleNetwork").start();
    }

    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        // Original PersistentData fresh-save branch starts with 100 rubies.
        // Never overwrite an existing balance (including a legitimate zero).
        android.content.SharedPreferences initial=getSharedPreferences("oracle",MODE_PRIVATE);
        if(!initial.contains("rubies"))initial.edit().putLong("rubies",100).commit();
        TextView loading=new TextView(this);
        loading.setText("I, Oracle");
        loading.setGravity(android.view.Gravity.CENTER);
        setContentView(loading);
        immersive();
        final File root=new File(getFilesDir(),"data");
        new Thread(()->{
            try {
                System.loadLibrary("ioracle");
                extractAssets(root);
                runOnUiThread(()->{
                    if(!isFinishing()&&!isDestroyed())startGame(root);
                });
            } catch (Exception | LinkageError ex) {
                android.util.Log.e("IOracle","Asset/native startup",ex);
                runOnUiThread(()->{if(!isFinishing()&&!isDestroyed())showError(ex.toString());});
            }
        },"OracleStartup").start();
    }

    private void startGame(File root) {
        libraryLoaded=true;
        try {
            database=new OracleDatabase(getApplicationContext());
            rubies=getSharedPreferences("oracle",MODE_PRIVATE).getLong("rubies",0);
            musicEnabled=getSharedPreferences("oracle",MODE_PRIVATE).getBoolean("music_enabled",true);
            soundEnabled=getSharedPreferences("oracle",MODE_PRIVATE).getBoolean("sound_enabled",true);
            initAudio(root);
            tutorialSeen=getSharedPreferences("oracle",MODE_PRIVATE).getBoolean("tutorial_seen",false);
            File saveDir=new File(getFilesDir(),"save");
            if(!saveDir.isDirectory()&&!saveDir.mkdirs())throw new IOException("Cannot create save directory");
            nativePopulationPath(new File(saveDir,"population_v1.txt").getAbsolutePath());
            surface = new GLSurfaceView(this);
            surface.setEGLContextClientVersion(1);
            surface.setPreserveEGLContextOnPause(true);
            surface.setRenderer(new GLSurfaceView.Renderer() {
                private int width, height;
                @Override public void onSurfaceCreated(GL10 gl, EGLConfig config) {
                    nativeInitialized=false;
                    renderReady=false;
                    String error = nativeStart(root.getAbsolutePath());
                    if (error != null) {runOnUiThread(() -> showError(error));return;}
                    if(!plantSaveReady){
                        try{
                            android.content.SharedPreferences prefs=getSharedPreferences("oracle",MODE_PRIVATE);
                            boolean modern=prefs.contains("plants_v2");
                            String saved=prefs.getString(modern?"plants_v2":"plants_v1","");
                            String[] parts=saved.isEmpty()?new String[0]:saved.split(",");
                            int stride=modern?6:5;
                            if(parts.length%stride!=0)throw new IOException("Invalid plant save");
                            long[] state=new long[1+parts.length/stride*6];state[0]=prefs.getLong("rubies",0);
                            for(int i=0,j=1;i<parts.length;i+=stride,j+=6){
                                for(int k=0;k<stride;k++)state[j+k]=Long.parseLong(parts[i+k]);
                                if(!modern)state[j+5]=1;
                            }
                            plantSaveReady=nativeRestorePlants(state,prefs.getString("terrain_v1",""));
                        }catch(Exception e){plantSaveReady=false;}
                        if(!plantSaveReady)notifyUser("Plant save could not be restored; purchases disabled.");
                    }
                    nativeInitialized=true;
                    runOnUiThread(()->{
                        if(editorToolbar!=null)closeEditor();
                        if(!initialConnectionStarted && !isFinishing() && !isDestroyed()){
                            initialConnectionStarted=true;
                            connect();
                        }
                    });
                }
                @Override public void onSurfaceChanged(GL10 gl, int w, int h) {
                    width = w; height = h;
                }
                @Override public void onDrawFrame(GL10 gl) {
                    if(!nativeInitialized || width<=0 || height<=0)return;
                    nativeDraw(width,height);
                    renderReady=nativeIsReady();
                    if(renderReady&&connected&&!tutorialSeen&&!tutorialScheduled){
                        tutorialScheduled=true;
                        runOnUiThread(()->{if(!isFinishing()&&!isDestroyed())showTutorial(1);});
                    }
                    if(renderReady&&connected&&waitingForFirstQuestion&&nativeFirstQuestionVisible()){
                        waitingForFirstQuestion=false;
                        firstWagerPending=true;
                        runOnUiThread(()->{if(!isFinishing()&&!isDestroyed())showTutorial(2);});
                    }
                }
            });
            surface.setRenderMode(GLSurfaceView.RENDERMODE_WHEN_DIRTY);
            gameLayout=new android.widget.FrameLayout(this);
            gameLayout.addView(surface,new android.widget.FrameLayout.LayoutParams(-1,-1));
            setContentView(gameLayout);
            immersive();
            surface.setOnTouchListener((v,event)->{
                int action=event.getActionMasked();
                if(!renderReady){if(action==android.view.MotionEvent.ACTION_UP&&!connecting)connect();return true;}
                if(inputPending)return true;
                if(event.getPointerCount()>=2){
                    if(action==android.view.MotionEvent.ACTION_POINTER_UP){pinching=true;pinchDistance=0;return true;}
                    float dx=event.getX(0)-event.getX(1),dy=event.getY(0)-event.getY(1);
                    float distance=(float)Math.hypot(dx,dy);
                    if(!pinching){
                        pinching=true;
                        int width=v.getWidth(),height=v.getHeight();
                        surface.queueEvent(()->nativeMenuTouch(0,0,2,width,height,false));
                    }else if(pinchDistance>0 && distance>0 && action==android.view.MotionEvent.ACTION_MOVE){
                        float factor=distance/pinchDistance;
                        surface.queueEvent(()->nativeCameraZoom(factor));
                    }
                    pinchDistance=distance;return true;
                }
                if(pinching){
                    if(action==android.view.MotionEvent.ACTION_UP||action==android.view.MotionEvent.ACTION_CANCEL){
                        pinching=false;pinchDistance=0;
                    }
                    return true;
                }
                int phase=action==android.view.MotionEvent.ACTION_DOWN?0:
                    action==android.view.MotionEvent.ACTION_UP?1:
                    action==android.view.MotionEvent.ACTION_CANCEL?2:
                    action==android.view.MotionEvent.ACTION_MOVE?3:-1;
                if(phase<0 || v.getWidth()==0 || v.getHeight()==0)return true;
                if(phase==0)lastMoveTime=0;
                if(phase==3){long now=event.getEventTime();if(now-lastMoveTime<33)return true;lastMoveTime=now;}
                if(phase==3 && !moveQueued.compareAndSet(false,true))return true;
                if(phase==1)inputPending=true;
                float x=event.getX(),y=event.getY();
                int width=v.getWidth(),height=v.getHeight();
                boolean placing=plantToPlace>=0;
                surface.queueEvent(()->{
                    int result;
                    try{result=nativeMenuTouch(x,y,phase,width,height,placing);}
                    finally{if(phase==3)moveQueued.set(false);}
                    if(phase!=1)return;
                    if(result<=-7000 && result>=-8023){
                        String before=nativeTerrainState();
                        String after=before==null?null:nativeEditTerrain(-7000-result);
                        if(after!=null){
                            if(!getSharedPreferences("oracle",MODE_PRIVATE).edit().putString("terrain_v1",after).commit()){
                                nativeRestoreTerrain(before);
                                notifyUser("Terrain save failed; edit rolled back.");
                            }
                        }else notifyUser("That tile cannot be edited.");
                        runOnUiThread(()->inputPending=false);
                        return;
                    }
                    final int picked=result<=-4000 && result>=-4011?nativeQuestionAt(-4000-result):-1;
                    final int resolved=result<=-5000 && result>=-5011?nativeResultAt(-5000-result):-1;
                    final String[][] story=result==-6?nativeFollowerStory():null;
                    runOnUiThread(()->{
                        inputPending=false;
                        if(isFinishing()||isDestroyed())return;
                        if(story!=null && story.length==1 && plantToPlace<0){showFollowerStory(story[0]);}
                        else if(resolved>=0 && plantToPlace<0){showResolution(resolved);}
                        else if(picked>=0 && plantToPlace<0){
                            String[][] rows=nativeQuestionRows();
                            if(rows!=null)for(String[] row:rows)if(Integer.parseInt(row[0])==picked){showQuestion(row);break;}
                        }else if(result==-4 && plantToPlace<0)showPlants();
                        else if(result==-5 && plantToPlace<0)showQuestions();
                        else if(result<=-6000 && result>=-6063 && plantToPlace<0)showPlantStats(-6000-result);
                        else if(result<=-3000 && result>=-3063){if(plantToPlace<0)plantAction(-1,-3000-result,0);}
                        else if(result==-7 && plantToPlace>=0){
                            plantToPlace=-1;surface.queueEvent(()->nativeSetPlacement(-1));
                        }else if(result<=-1000 && result>=-2023 && plantToPlace>=0){
                            int cell=-1000-result,type=plantToPlace;
                            plantToPlace=-1;surface.queueEvent(()->nativeSetPlacement(-1));
                            plantAction(type,cell/32,cell%32);
                        }else if(result==-3 && plantToPlace<0){
                            selectedQuestion=null;showGameMenu();
                        }
                        else if(result==-2){selectedQuestion=null;resolutionID=-1;if(tutorialStage>0)finishTutorial();}
                        else if((result==-20||result==-21)&&selectedQuestion!=null)confirmLifeline(result==-20?0:1);
                        else if(result>=100 && selectedQuestion==null)panelAction(result);
                        else if(result<=-11 && result>=-15 && selectedQuestion!=null && selectedAnswer>=0){
                            predict(Integer.parseInt(selectedQuestion[0]),selectedAnswer,-10-result);
                        }else if(result>=0 && selectedQuestion!=null){
                            String[] row=selectedQuestion;
                            int qid=Integer.parseInt(row[0]);
                            if(Integer.parseInt(row[4])==1 && database.prediction(qid,1)==null){
                                voteSurvey(row,result);
                                return;
                            }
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
            if(renderingActive){frameHandler.removeCallbacks(renderPump);frameHandler.post(renderPump);}
            else surface.onPause();
            pollHandler.postDelayed(pollTask,30000);
        } catch (Exception | LinkageError ex) { android.util.Log.e("IOracle","Activity startup",ex);showError(ex.toString()); }
    }

    private void panel(String title,String[] labels,int[] ids){
        selectedQuestion=null;
        surface.queueEvent(()->{
            if(!nativeShowPanel(title,labels,ids,null))notifyUser("Unable to open menu.");
        });
    }
    private void showTutorial(int stage){
        tutorialStage=stage;
        String text=stage==1?"Hello and welcome to I,Oracle, the game where you try to predict the future!":
                    stage==2?"Tap a follower with a question mark to make a prediction.":
                    "Great! Now we will have to wait to see if your prediction is correct. Tap on the other followers to answer more questions.";
        String art=stage==1?"gfx/menus/title":stage==2?"gfx/menus/help_screen_01":"gfx/menus/help_screen_03";
        selectedQuestion=null;
        surface.queueEvent(()->{
            if(!nativeShowPanel(text,new String[]{"Continue"},new int[]{128},art))
                runOnUiThread(()->{finishTutorial();notifyUser(text);});
        });
    }
    private void finishTutorial(){
        tutorialStage=0;tutorialSeen=true;waitingForFirstQuestion=false;firstWagerPending=false;
        nativeStartSpawning(false);
        getSharedPreferences("oracle",MODE_PRIVATE).edit().putBoolean("tutorial_seen",true).apply();
    }
    private void creditClaimRubies() throws IOException {
        android.content.SharedPreferences prefs=getSharedPreferences("oracle",MODE_PRIVATE);
        android.content.SharedPreferences.Editor edit=prefs.edit();
        long amount=prefs.getLong("rubies",0);
        boolean changed=false;
        for(int qid:database.rubyClaims()){
            String key="resolution_ruby_"+qid;
            if(prefs.getBoolean(key,false))continue;
            if(amount>=Integer.MAX_VALUE)throw new IOException("Ruby balance full");
            ++amount;edit.putBoolean(key,true);changed=true;
        }
        if(changed && !edit.putLong("rubies",amount).commit())throw new IOException("Could not save resolution reward");
        rubies=amount;nativeRubyBalance(amount);
    }
    private void showResolution(int qid){
        if(connecting)return;
        String[] row=database.resolution(qid);
        if(row==null){notifyUser("This answer has already been revealed.");return;}
        resolutionID=qid;
        boolean correct="1".equals(row[5]);
        playSound(correct?"correct":"wrong");
        if(correct)playSound("cheering");
        String title=(correct?"Correct!":"Incorrect")+"\n"+row[0]+"\nYou chose: "+row[1]+"\nAnswer: "+row[2]+"\n"+row[3];
        String[] question=database.question(qid);
        boolean survey=question!=null && Integer.parseInt(question[4])==1;
        if(survey){surveyChartID=qid;panel(title,new String[]{correct?"Collect followers and 1 ruby":"Continue","Survey results"},new int[]{127,144});}
        else panel(title,new String[]{correct?"Collect followers and 1 ruby":"Continue"},new int[]{127});
    }
    private void claimResolution(){
        if(connecting || resolutionID<0)return;
        final int qid=resolutionID;resolutionID=-1;
        String[] row=database.resolution(qid);
        if(row==null)return;
        final boolean correct="1".equals(row[5]);
        connecting=true;
        new Thread(()->{
            try{
                if(!database.claim(qid))return;
                surface.queueEvent(()->nativeResolveAnimation(qid,correct));
                creditClaimRubies();
                population=restorePopulation();
                if(correct)playSound("grow");
                notifyUser(correct?"Prediction resolved!":"Prediction resolved.");
            }catch(Exception e){notifyUser("Could not complete resolution: "+e.getMessage());}
            finally{runOnUiThread(()->connecting=false);}
        },"OracleResolution").start();
    }
    private void initAudio(File root){
        try{
            soundPool=new android.media.SoundPool.Builder().setMaxStreams(5)
                .setAudioAttributes(new android.media.AudioAttributes.Builder().setUsage(android.media.AudioAttributes.USAGE_GAME)
                .setContentType(android.media.AudioAttributes.CONTENT_TYPE_SONIFICATION).build()).build();
            for(String name:new String[]{"bet1","bet2","bet3","bet4","bet5","correct","wrong","cheering","grow","ztink"}){
                File file=new File(root,"audio/sfx/"+name+".wav");
                if(file.isFile())sounds.put(name,soundPool.load(file.getAbsolutePath(),1));
            }
            File theme=new File(root,"audio/music/iOTheme1test.mp3");
            if(theme.isFile()){
                music=new android.media.MediaPlayer();
                music.setDataSource(theme.getAbsolutePath());music.setLooping(true);
                music.setVolume(.65f,.65f);music.prepare();if(musicEnabled)music.start();
            }
        }catch(Exception e){android.util.Log.w("IOracle","Audio initialization",e);}
    }
    private void playSound(String name){
        if(!soundEnabled)return;
        Integer sample=sounds.get(name);
        android.media.SoundPool pool=soundPool;
        if(pool!=null && sample!=null)try{pool.play(sample,1,1,1,0,1);}catch(IllegalStateException ignored){}
    }
    private void showEditor(){
        if(!plantSaveReady || connecting || editorToolbar!=null || !renderReady)return;
        editorMode=1;editorLocked=false;selectedQuestion=null;plantToPlace=-1;
        editorToolbar=new android.widget.LinearLayout(this);
        editorToolbar.setOrientation(android.widget.LinearLayout.HORIZONTAL);
        editorToolbar.setBackgroundColor(0xDD243A37);
        String[] labels={"Ground","Shovel","Path","Lock","Exit"};
        android.widget.Button[] buttons=new android.widget.Button[5];
        for(int i=0;i<5;i++){
            final int index=i;
            android.widget.Button button=new android.widget.Button(this);
            buttons[i]=button;button.setText(labels[i]);button.setAllCaps(false);
            button.setTextSize(12);button.setMinWidth(0);button.setMinimumWidth(0);
            button.setPadding(0,0,0,0);
            editorToolbar.addView(button,new android.widget.LinearLayout.LayoutParams(0,-2,1));
            button.setOnClickListener(v->{
                if(index==4){closeEditor();return;}
                if(index==3)editorLocked=!editorLocked;
                else{editorMode=index+1;editorLocked=false;}
                for(int j=0;j<3;j++)buttons[j].setAlpha(!editorLocked&&editorMode==j+1?1f:.65f);
                buttons[3].setText(editorLocked?"Unlock":"Lock");
                final int mode=editorLocked?0:editorMode;
                surface.queueEvent(()->nativeEditorMode(mode));
            });
        }
        buttons[1].setAlpha(.65f);buttons[2].setAlpha(.65f);
        android.widget.FrameLayout.LayoutParams params=new android.widget.FrameLayout.LayoutParams(-1,-2,android.view.Gravity.BOTTOM);
        gameLayout.addView(editorToolbar,params);
        surface.queueEvent(()->nativeEditorMode(1));
    }

    private void closeEditor(){
        if(editorToolbar==null)return;
        gameLayout.removeView(editorToolbar);editorToolbar=null;
        surface.queueEvent(()->nativeEditorMode(-1));
    }

    @Override public void onBackPressed(){
        if(editorToolbar!=null){closeEditor();return;}
        super.onBackPressed();
    }

    private void showGameMenu(){
        selectedQuestion=null;
        surface.queueEvent(()->{
            if(!nativeShowPanel("Main Menu",new String[]{"Options","Store","Get Rubies","Level Edit","Back"},
                new int[]{103,197,106,199,136},"mainmenu"))notifyUser("Unable to open menu.");
        });
    }
    private void panelAction(int action){
        surface.queueEvent(()->nativeShowQuestion(0,-1));
        if(action==100)showQuestions();
        else if(action==101)refreshAnswers();
        else if(action==102)connect();
        else if(action==103)panel("Options",new String[]{"Leaderboards","Submit question","Settings","Questions"},new int[]{129,107,130,198});
        else if(action==197)showPlants();
        else if(action==198)panel("Questions",new String[]{"Active questions","My predictions","Refresh questions","Main Menu"},new int[]{100,101,102,126});
        else if(action==129)panel("Leaderboards",new String[]{"Weekly leaderboard","Monthly leaderboard"},new int[]{104,105});
        else if(action==130)panel("Settings",new String[]{"Music: "+(musicEnabled?"On":"Off"),"Sound: "+(soundEnabled?"On":"Off"),"Replay tutorial","Editor"},new int[]{131,132,133,199});
        else if(action==199)showEditor();
        else if(action==131){
            musicEnabled=!musicEnabled;
            getSharedPreferences("oracle",MODE_PRIVATE).edit().putBoolean("music_enabled",musicEnabled).apply();
            if(music!=null)try{if(musicEnabled)music.start();else music.pause();}catch(IllegalStateException ignored){}
            panelAction(130);
        }
        else if(action==132){
            soundEnabled=!soundEnabled;
            getSharedPreferences("oracle",MODE_PRIVATE).edit().putBoolean("sound_enabled",soundEnabled).apply();
            panelAction(130);
        }
        else if(action==133)showTutorial(1);
        else if(action==128){
            if(tutorialStage==1){
                tutorialStage=0;waitingForFirstQuestion=true;firstWagerPending=false;
                nativeStartSpawning(true);
                if(eligibleQuestions==0)showOutOfStuffToDo();
            }else if(tutorialStage==2){
                tutorialStage=0;tutorialSeen=true;
                getSharedPreferences("oracle",MODE_PRIVATE).edit().putBoolean("tutorial_seen",true).apply();
            }else finishTutorial();
        }
        else if(action==104)showAux(7,null);
        else if(action==105)showAux(30,null);
        else if(action==106)showAux(2,null);
        else if(action==107)submitQuestion();
        else if(action==120){shopPage++;showPlantPage();}
        else if(action==134 && selectedPlant>=0 && shopRows!=null){
            for(String[] row:shopRows)if(Integer.parseInt(row[0])==selectedPlant){
                int price=Integer.parseInt(row[1]);
                if(rubies<price){notifyUser("Not enough rubies.");showPlantPage();return;}
                plantToPlace=selectedPlant;plantPrice=price;selectedPlant=-1;
                final int type=plantToPlace;
                surface.queueEvent(()->nativeSetPlacement(type));return;
            }
        }
        else if(action==135){selectedPlant=-1;showPlantPage();}
        else if(action==121 && plantToPlace>=0){int type=plantToPlace;plantToPlace=-1;plantAction(type,selectedCell/32,selectedCell%32);}
        else if(action==122){notifyUser("Tap an empty grass tile.");}
        else if(action==123){plantToPlace=-1;surface.queueEvent(()->nativeSetPlacement(-1));}
        else if(action==124){questionPage++;showQuestionPage();}
        else if(action==125){resultPage++;showResultPage();}
        else if(action==126){showGameMenu();}
        else if(action==136 || action==137){/* Continue closes the popup. */}
        else if(action==127){claimResolution();}
        else if(action==146)purchaseLifeline();
        else if(action==147 && lifelineQuestion!=null){String[] row=lifelineQuestion;lifelineQuestion=null;showQuestion(row);}
        else if(action==144)showSurveyChart();
        else if(action==145 && surveyChartID>=0){int id=surveyChartID;surveyChartID=-1;showResolution(id);}
        else if(action>=300 && action<303 && listedQuestions!=null){
            int index=questionPage*3+action-300;
            if(index<listedQuestions.length)showQuestion(listedQuestions[index]);
        }
        else if(action>=200 && action<212 && shopRows!=null){
            for(String[] row:shopRows)if(Integer.parseInt(row[0])==action-200){
                selectedPlant=action-200;
                panel("Plant "+(selectedPlant+1)+"\nPrice: "+row[1]+" rubies\nCapacity: +"+row[2]+"\nGenerates "+row[3]+" rubies every "+row[4]+"s\nLove: "+row[5],
                    new String[]{"Place plant","Back to store"},new int[]{134,135});
                return;
            }
        }
    }
    private String duration(long seconds){
        if(seconds>=86400)return (seconds/86400)+"d "+((seconds%86400)/3600)+"h";
        if(seconds>=3600)return (seconds/3600)+"h "+((seconds%3600)/60)+"m";
        if(seconds>=60)return (seconds/60)+"m "+(seconds%60)+"s";
        return seconds+"s";
    }
    private void showPlantStats(int index){
        if(connecting)return;
        String[][] rows=nativePlantStats(index);
        if(rows==null||rows.length!=1)return;
        String[] row=rows[0];
        String text="Next Ruby Spawn: "+("1".equals(row[6])?"Ready":duration(Long.parseLong(row[1])))+
            "\nRegen: +"+row[2]+" rubies / "+duration(Long.parseLong(row[3]))+
            "\nPopulation Cap: +"+row[4]+" people\nLove Factor: +"+row[5]+" love";
        selectedQuestion=null;
        surface.queueEvent(()->{
            if(!nativeShowPanel(text,new String[]{"Continue"},new int[]{136},"plantstat:"+row[0]))
                notifyUser("Unable to open plant statistics.");
        });
    }
    private void showPlants(){
        if(connecting||!plantSaveReady)return;
        shopRows=nativePlantCatalog();shopPage=0;
        if(shopRows==null||shopRows.length==0){notifyUser("Plant catalog unavailable. Refresh questions.");return;}
        showPlantPage();
    }
    private void showPlantPage(){
        int pages=(shopRows.length+8)/9;
        shopPage%=pages;
        java.util.ArrayList<String> labels=new java.util.ArrayList<>();
        java.util.ArrayList<Integer> ids=new java.util.ArrayList<>();
        for(int i=shopPage*9;i<Math.min(shopRows.length,shopPage*9+9);++i){
            String[] row=shopRows[i];
            labels.add(row[1]);
            ids.add(200+Integer.parseInt(row[0]));
        }
        if(pages>1){labels.add("Next page");ids.add(120);}
        int[] codes=new int[ids.size()];for(int i=0;i<codes.length;++i)codes[i]=ids.get(i);
        selectedQuestion=null;
        String title="STORE ("+(shopPage+1)+"/"+pages+")";
        String[] names=labels.toArray(new String[0]);
        surface.queueEvent(()->{
            if(!nativeShowPanel(title,names,codes,"store"))notifyUser("Unable to open store.");
        });
    }
    private void plantAction(int type,int x,int y){
        if(connecting || !plantSaveReady)return;
        connecting=true;
        final long balance=rubies;
        surface.queueEvent(()->{
            android.content.SharedPreferences prefs=getSharedPreferences("oracle",MODE_PRIVATE);
            String terrainBefore=nativeTerrainState();
            long[] before=nativePlantAction(-2,0,0,balance);
            long[] after=before==null||terrainBefore==null?null:nativePlantAction(type,x,y,balance);
            String message="Plant unavailable or insufficient rubies.";
            if(after!=null){
                StringBuilder saved=new StringBuilder();
                for(int i=1;i<after.length;i++){if(i>1)saved.append(',');saved.append(after[i]);}
                android.content.SharedPreferences.Editor save=prefs.edit().putString("plants_v2",saved.toString()).putLong("rubies",after[0]);
                String terrainAfter=nativeTerrainState();
                if(terrainAfter!=null && save.putString("terrain_v1",terrainAfter).commit()){
                    rubies=after[0];if(type<0)playSound("ztink");message=type<0?"Collected "+(after[0]-balance)+" rubies":"Plant purchased.";
                }else{
                    plantSaveReady=nativeRestorePlants(before,terrainBefore);
                    message="Save failed; plant action rolled back.";
                }
            }
            notifyUser(message);
            runOnUiThread(()->connecting=false);
        });
    }
    private void submitQuestion(){
        android.widget.LinearLayout layout=new android.widget.LinearLayout(this);
        layout.setOrientation(android.widget.LinearLayout.VERTICAL);layout.setPadding(24,0,24,0);
        android.widget.EditText[] fields=new android.widget.EditText[5];
        for(int i=0;i<5;++i){
            fields[i]=new android.widget.EditText(this);
            fields[i].setHint(i==0?"Question":"Answer "+i+(i>=3?" (optional)":""));
            fields[i].setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(255)});
            layout.addView(fields[i]);
        }
        android.app.AlertDialog dialog=new android.app.AlertDialog.Builder(this).setTitle("Submit a question").setView(layout)
            .setNegativeButton("Cancel",null).setPositiveButton("Submit",null).create();
        dialog.setOnShowListener(v->dialog.getButton(android.app.AlertDialog.BUTTON_POSITIVE).setOnClickListener(button->{
            String[] form=new String[5];
            java.util.HashSet<String> choices=new java.util.HashSet<>();
            try{
                for(int i=0;i<5;++i){
                    String value=fields[i].getText().toString().trim();
                    if(i==0&&value.isEmpty()){fields[i].setError("Enter a question");return;}
                    if(i>0&&!value.isEmpty()&&!choices.add(value)){fields[i].setError("Answers must be distinct");return;}
                    form[i]=java.net.URLEncoder.encode(value,"UTF-8");
                }
            }catch(java.io.UnsupportedEncodingException impossible){throw new AssertionError(impossible);}
            if(choices.size()<2){fields[2].setError("Enter at least two answers");return;}
            dialog.dismiss();showAux(3,form);
        }));
        dialog.show();
    }
    private void showAux(int kind,String[] fields){
        if(connecting)return;
        connecting=true;
        new Thread(()->{
            try {
                String[][] rows=aux(kind,fields);
                java.util.ArrayList<String> lines=new java.util.ArrayList<>();
                String title;
                if(kind==2){
                    long amount=0;
                    for(String[] row:rows){amount=Math.addExact(amount,Long.parseLong(row[0]));lines.add("+"+row[0]+" rubies — "+row[1]);}
                    if(amount>0){
                        long updated=Math.addExact(rubies,amount);
                        if(updated>Integer.MAX_VALUE)throw new IOException("Ruby balance exceeds original integer range");
                        if(!getSharedPreferences("oracle",MODE_PRIVATE).edit().putLong("rubies",updated).commit())
                            throw new IOException("Could not save ruby balance");
                        rubies=updated;
                        nativeRubyBalance(updated);
                    }
                    title="Rewards";if(lines.isEmpty())lines.add("No pending rewards.");
                }else if(kind==3){title="Question submitted";lines.add("Your question is awaiting admin review.");}
                else{
                    title=kind==7?"Weekly leaderboard":"Monthly leaderboard";
                    if(rows.length>0){
                        for(int i=1;i<rows.length;++i)lines.add(i+") "+rows[i][0]+" — "+rows[i][1]);
                        lines.add("My position: "+rows[0][0]);
                    }
                }
                final String heading=title;
                runOnUiThread(()->{
                    if(!isFinishing()&&!isDestroyed())showResults(heading,lines.toArray(new String[0]));
                });
            }catch(Exception e){notifyUser("Request failed: "+e.getMessage());}
            finally{runOnUiThread(()->connecting=false);}
        },"OracleAux").start();
    }
    private void showOutOfStuffToDo(){
        panel("It looks like you've done everything for the day. Come back tommorow to see your results and answer more questions.\n\nIf you want to decorate your world, check out the store. Tap the help button for more information.",
            new String[]{"Continue"},new int[]{136});
    }
    private void showQuestions(){
        String[][] rows=nativeQuestionRows();
        java.util.ArrayList<String[]> available=new java.util.ArrayList<>();
        if(rows!=null)for(String[] row:rows)if(database.prediction(Integer.parseInt(row[0]))==null)available.add(row);
        listedQuestions=available.toArray(new String[0][]);questionPage=0;
        if(listedQuestions.length==0){
            showOutOfStuffToDo();return;
        }
        showQuestionPage();
    }
    private void showQuestionPage(){
        int pages=(listedQuestions.length+2)/3;questionPage%=pages;
        java.util.ArrayList<String> labels=new java.util.ArrayList<>();
        java.util.ArrayList<Integer> ids=new java.util.ArrayList<>();
        for(int i=questionPage*3;i<Math.min(listedQuestions.length,questionPage*3+3);i++){
            labels.add(listedQuestions[i][1]);ids.add(300+i-questionPage*3);
        }
        if(pages>1){labels.add("Next page");ids.add(124);}
        int[] codes=new int[ids.size()];for(int i=0;i<codes.length;++i)codes[i]=ids.get(i);
        panel("Active questions ("+(questionPage+1)+"/"+pages+")",labels.toArray(new String[0]),codes);
    }
    private void showResults(String title,String[] results){
        displayedResults=results;resultTitle=title;resultPage=0;showResultPage();
    }
    private void showResultPage(){
        int count=displayedResults.length;
        if(count==0){panel(resultTitle,new String[]{"Nothing to show yet","Menu"},new int[]{126,126});return;}
        resultPage%=count;
        panel(resultTitle+" ("+(resultPage+1)+"/"+count+")\n"+displayedResults[resultPage],
            new String[]{count>1?"Next":"Done","Menu"},new int[]{count>1?125:126,126});
    }
    private void showFollowerStory(String[] row){
        String[] categories={"Sports","Financial","Movies","Weather","Music","Pop culture"};
        int cat=Integer.parseInt(row[3]);
        boolean couple="1".equals(row[5]);
        long birth=Long.parseLong(row[2]);
        String date=birth>0?new java.text.SimpleDateFormat("MMM d, yyyy",java.util.Locale.US).format(new java.util.Date(birth*1000L)):"Not recorded";
        String text="Name: "+(row[0].isEmpty()?"Not recorded":row[0]);
        if(couple)text+=" & "+(row[1].isEmpty()?"Not recorded":row[1]);
        long anniversary=row.length>7?Long.parseLong(row[7]):0;
        String anniversaryDate=anniversary>0?new java.text.SimpleDateFormat("MMM d, yyyy",java.util.Locale.US).format(new java.util.Date(anniversary*1000L)):"Not recorded";
        text+="\n"+(couple?"Anniversary: "+anniversaryDate:"Birthday: "+date);
        text+="\nCategory: "+(cat>=0&&cat<categories.length?categories[cat]:"Unknown");
        if(!couple)text+="\nDenomination: "+row[4];
        text+="\nRelationship Status: "+(couple?"In a relationship":"Single");
        if(Integer.parseInt(row[6])>=0)text+="\nWaiting for a prediction result";
        final String title=text;
        selectedQuestion=null;
        surface.queueEvent(()->nativeShowPanel(title,new String[]{"Continue"},new int[]{137},"story"));
    }
    private void confirmLifeline(int choice){
        if(connecting||selectedQuestion==null)return;
        String[] row=selectedQuestion;
        boolean survey=Integer.parseInt(row[4])==1;
        if(survey&&database.prediction(Integer.parseInt(row[0]),1)==null)return;
        int id=choice+(survey?2:0),price=nativeLifelinePrice(id);
        if(price<0){notifyUser("Lifeline unavailable.");return;}
        lifelineQuestion=row;lifelineID=id;
        String name=id==0?"Ask Masters":id==1?"Ask Audience":id==2?"Remove Lowest 1":"Remove Lowest 2";
        if(rubies<price)panel("You don't have enough rubies for this purchase.",new String[]{"Continue"},new int[]{147});
        else panel(name+" — "+price+" rubies. Would you like to use Life Line?",
            new String[]{"Yes","No"},new int[]{146,147});
    }
    private long[] pollCounts(String[] question,int kind) throws IOException {
        String[][] rows=aux(kind,new String[]{question[0]});
        int n=(question.length-5)/2;
        if(n<2||n>4)throw new IOException("Invalid question answers");
        long[] counts=new long[n];
        java.util.HashSet<Integer> seen=new java.util.HashSet<>();
        for(String[] row:rows){
            int id=Integer.parseInt(row[0]);long count=Long.parseLong(row[1]);boolean found=false;
            if(count<0||!seen.add(id))throw new IOException("Invalid poll count");
            for(int i=0;i<n;i++)if(Integer.parseInt(question[5+i*2])==id){counts[i]=count;found=true;break;}
            if(!found)throw new IOException("Unknown poll answer");
        }
        return counts;
    }
    private void purchaseLifeline(){
        if(connecting||lifelineQuestion==null)return;
        final String[] row=lifelineQuestion;final int id=lifelineID,price=nativeLifelinePrice(id);
        lifelineQuestion=null;
        if(price<0||rubies<price){showQuestion(row);return;}
        connecting=true;
        new Thread(()->{
            try{
                // Preserve original confirmLifeline.xml routing, even though
                // the two prediction labels appear swapped in question.xml.
                long[] counts=pollCounts(row,id==1?41:40);
                long total=0;for(long count:counts)total+=count;
                if(total==0)throw new IOException("No responses available");
                String[] labels=new String[counts.length];
                boolean[] low=new boolean[counts.length];
                if(id>=2)for(int k=0;k<Math.min(id-1,counts.length-1);k++){
                    int best=-1;for(int i=0;i<counts.length;i++)if(!low[i]&&(best<0||counts[i]<counts[best]))best=i;
                    low[best]=true;
                }
                for(int i=0;i<labels.length;i++)labels[i]=(id<2?String.format(java.util.Locale.US,"(%.1f%%) - ",100.0*counts[i]/total):low[i]?"(Lowest) - ":"")+row[6+i*2];
                runOnUiThread(()->{
                    if(isFinishing()||isDestroyed()){connecting=false;return;}
                    selectedQuestion=row;selectedAnswer=-1;inputPending=true;
                    surface.queueEvent(()->{
                        boolean opened=nativeShowHintQuestion(Integer.parseInt(row[0]),id>=2,labels);
                        runOnUiThread(()->{
                            inputPending=false;connecting=false;
                            if(!opened){selectedQuestion=null;notifyUser("Question unavailable.");return;}
                            android.content.SharedPreferences prefs=getSharedPreferences("oracle",MODE_PRIVATE);
                            long balance=prefs.getLong("rubies",0);
                            if(balance<price||!prefs.edit().putLong("rubies",balance-price).commit()){
                                selectedQuestion=null;surface.queueEvent(()->nativeShowQuestion(0,-1));
                                notifyUser("Could not save lifeline purchase.");return;
                            }
                            rubies=balance-price;nativeRubyBalance(rubies);
                        });
                    });
                });
            }catch(Exception e){runOnUiThread(()->{connecting=false;notifyUser(e.getMessage());showQuestion(row);});}
        },"OracleLifeline").start();
    }
    private void showSurveyChart(){
        if(connecting||surveyChartID<0)return;
        int qid=surveyChartID;String[] question=database.question(qid);
        if(question==null)return;
        connecting=true;
        new Thread(()->{
            try{
                long[] counts=pollCounts(question,42);
                long total=0;for(long count:counts)total+=count;
                String[] labels=new String[counts.length];int[] percents=new int[counts.length];
                for(int i=0;i<counts.length;i++){
                    percents[i]=total==0?0:(int)Math.round(1000.0*counts[i]/total);
                    labels[i]=question[6+i*2]+String.format(java.util.Locale.US," — %.1f%%",percents[i]/10.0);
                }
                final String title=question[1]+"\n"+total+" survey responses";
                runOnUiThread(()->{
                    connecting=false;selectedQuestion=null;
                    surface.queueEvent(()->{
                        if(!nativeShowSurveyChart(title,labels,percents))
                            runOnUiThread(()->showResolution(qid));
                    });
                });
            }catch(Exception e){runOnUiThread(()->{connecting=false;notifyUser(e.getMessage());showResolution(qid);});}
        },"OracleSurveyResults").start();
    }
    private void showQuestion(String[] row) {
        int qid=Integer.parseInt(row[0]);
        if(!connected || connecting || database.prediction(qid)!=null)return;
        android.content.SharedPreferences prefs=getSharedPreferences("oracle",MODE_PRIVATE);
        String receipt="question_paid_"+qid;
        boolean voted=Integer.parseInt(row[4])==1 && database.prediction(qid,1)!=null;
        // The original charges when the questioner is touched. Retain a
        // durable receipt across retries, back navigation and survey stages.
        int cost=(voted||prefs.contains(receipt))?0:nativeQuestionCost();
        long balance=prefs.getLong("rubies",0);
        if(cost>balance){
            panel("You don't have enough rubies for this purchase.",new String[]{"Continue"},new int[]{136});
            return;
        }
        boolean newReceipt=!voted&&!prefs.contains(receipt);
        if(newReceipt && !prefs.edit().putLong("rubies",balance-cost).putInt(receipt,cost).commit()){
            notifyUser("Could not save ruby balance.");return;
        }
        rubies=balance-cost;nativeRubyBalance(rubies);
        selectedQuestion=row;selectedAnswer=-1;
        connecting=true;inputPending=true;
        surface.queueEvent(()->{
            boolean opened=voted?nativeShowSurveyPrediction(qid):nativeShowQuestion(qid,-1);
            runOnUiThread(()->{
                inputPending=false;connecting=false;
                if(!opened){
                    selectedQuestion=null;
                    if(newReceipt && prefs.edit().putLong("rubies",balance).remove(receipt).commit()){
                        rubies=balance;nativeRubyBalance(balance);
                    }
                    notifyUser("Question unavailable.");
                }
            });
        });
    }
    private void voteSurvey(String[] row,int answer){
        if(!connected||connecting)return;
        final int qid=Integer.parseInt(row[0]);
        connecting=true;
        new Thread(()->{
            try{
                submitPrediction(qid,answer,1,0);
                runOnUiThread(()->{
                    connecting=false;
                    if(isFinishing()||isDestroyed())return;
                    if(selectedQuestion!=null&&Integer.parseInt(selectedQuestion[0])==qid)showQuestion(row);
                });
            }catch(Exception e){
                nextFullPoll=0;
                notifyUser("Survey failed: "+e.getMessage());
                runOnUiThread(()->connecting=false);
            }
        },"OracleSurvey").start();
    }
    private void notifyUser(String message) {
        runOnUiThread(()->{if(!isFinishing()&&!isDestroyed())android.widget.Toast.makeText(this,message,android.widget.Toast.LENGTH_LONG).show();});
    }
    private void predict(int qid,int aid,int wager) {
        if(!connected){notifyUser("Connect to the server before making a prediction.");return;}
        if(connecting){notifyUser("Connection in progress. Try again shortly.");return;}
        connecting=true;
        new Thread(()->{
            try {
                submitPrediction(qid,aid,0,wager);
                playSound("bet"+wager);
                population=restorePopulation();
                surface.queueEvent(()->nativeShowQuestion(0,-1));
                runOnUiThread(()->{
                    selectedQuestion=null;
                    firstWagerPending=false;waitingForFirstQuestion=false;
                    nativeStartSpawning(false);
                    android.content.SharedPreferences prefs=getSharedPreferences("oracle",MODE_PRIVATE);
                    if(!prefs.getBoolean("tutorial_first_wager",false)){
                        prefs.edit().putBoolean("tutorial_first_wager",true).apply();
                        showTutorial(3);
                    }
                });

            }catch(Exception e){nextFullPoll=0;notifyUser("Prediction failed: "+e.getMessage());}
            finally{runOnUiThread(()->connecting=false);}
        },"OraclePrediction").start();
    }
    private void refreshAnswers() {
        if(connecting)return;
        connecting=true;
        new Thread(()->{
            try {
                downloadAnswers();
                creditClaimRubies();
                population=restorePopulation();
                String[] results=database.results();
                runOnUiThread(()->{
                    if(isFinishing()||isDestroyed())return;
                    showResults("My predictions",results);
                });
            }catch(Exception e){notifyUser("Result refresh failed: "+e.getMessage());}
            finally{runOnUiThread(()->connecting=false);}
        },"OracleAnswers").start();
    }

    private void showError(String message) {
        renderingActive=false;
        frameHandler.removeCallbacks(renderPump);
        pollHandler.removeCallbacks(pollTask);
        if(surface!=null)surface.onPause();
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

    private void immersive(){
        // Install the decor before accessing insets. PhoneWindow's controller
        // accessor can dereference a null DecorView during Activity.onCreate.
        final android.view.Window window=getWindow();
        final android.view.View decor=window.getDecorView();
        if(android.os.Build.VERSION.SDK_INT>=30){
            window.setDecorFitsSystemWindows(false);
            // An unattached view may not yet have a controller. Window focus
            // and onResume reapply immersive mode when the decor is attached.
            if(!decor.isAttachedToWindow())return;
            android.view.WindowInsetsController controller=decor.getWindowInsetsController();
            if(controller!=null){
                controller.hide(android.view.WindowInsets.Type.systemBars());
                controller.setSystemBarsBehavior(android.view.WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        }else{
            decor.setSystemUiVisibility(
                android.view.View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY|
                android.view.View.SYSTEM_UI_FLAG_FULLSCREEN|
                android.view.View.SYSTEM_UI_FLAG_HIDE_NAVIGATION|
                android.view.View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN|
                android.view.View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION|
                android.view.View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
    }
    @Override public void onWindowFocusChanged(boolean focused){
        super.onWindowFocusChanged(focused);
        if(focused)immersive();
    }
    @Override protected void onDestroy() {
        pollHandler.removeCallbacks(pollTask);
        renderingActive=false;frameHandler.removeCallbacks(renderPump);
        if(music!=null){music.release();music=null;}
        if(soundPool!=null){soundPool.release();soundPool=null;}
        super.onDestroy();
    }
    @Override protected void onPause() {
        renderingActive=false;frameHandler.removeCallbacks(renderPump);
        inputPending=false;pinching=false;pinchDistance=0;
        if(libraryLoaded && nativeInitialized)nativeSavePopulation();
        super.onPause(); if (surface != null) surface.onPause();
        if(music!=null)try{music.pause();}catch(IllegalStateException ignored){}
    }
    @Override protected void onResume() {
        super.onResume(); immersive(); if (surface != null) surface.onResume();
        renderingActive=true;frameHandler.removeCallbacks(renderPump);frameHandler.post(renderPump);
        if(musicEnabled&&music!=null)try{music.start();}catch(IllegalStateException ignored){}
    }
}
