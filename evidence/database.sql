-- Original iOracle.db3 schema from the IPA. All four tables are empty.
CREATE TABLE [Answers] ([QuestionID] INT NOT NULL, [AnswerID] INT NOT NULL, [Answer] TEXT (255), [Weight] REAL, PRIMARY KEY ([QuestionID], [AnswerID]));
CREATE TABLE [AnswerKey] ([QuestionID] INTEGER PRIMARY KEY, [AnswerID] INTEGER, [ActivationDate] DATETIME, [Source] CHAR (255));
CREATE TABLE [Predictions] ([QuestionID] INT, [Survey] INT DEFAULT(0), [AnswerID] INT, [DateAnswered] DATETIME, [Wager] INTEGER DEFAULT(0), PRIMARY KEY ([QuestionID], [Survey]));
CREATE TABLE [Questions] ([QuestionID] INT PRIMARY KEY NOT NULL UNIQUE, [Question] CHAR (255), [ExpiryDate] DATETIME, [Category] INT, [Type] INT);
-- Query observed in original ServerPoller strings:
-- SELECT * FROM Predictions WHERE NOT EXISTS (select * FROM AnswerKey WHERE AnswerKey.QuestionID = Predictions.QuestionID)
