

A Systematic Literature Review (SLR) is a structured, comprehensive, and reproducible method for identifying, evaluating, and synthesizing existing research related to a specific research question or topic. Unlike a traditional (narrative) review, which may be subjective and selective, an SLR follows a rigorous methodology that ensures transparency, repeatability, and minimizes researcher bias. https://www.researchgate.net/publication/302924724_Guidelines_for_performing_Systematic_Literature_Reviews_in_Software_Engineering 

Steps for performing a SLR - case study: machine learning for software defect prediction

Planning the Review
Goal and scope: define the motivation, core conceptual terms, objectives, and protocol of the SLR.
Steps:
1.1. Identify the need for the review, why the topic requires a systematic synthesis 
1.2. Define the research questions (RQs):
1.3. Develop a review protocol, i.e., a document describing how the review will be conducted:what databases will be searched (ACM, IEEE Xplore, SpringerLink, Scopus, etc.), search strings, inclusion and exclusion criteria, data extraction and synthesis procedures, quality assessment checklist.

Machine learning for software defect prediction

Goal: to identify, analyze, and synthesize research on how ML techniques have been applied to software defect prediction (SDP), including algorithms, datasets, metrics, and reported performance.

Scope keywords:
Domain: software defect prediction, bug prediction, fault prediction
Approach: machine learning, data mining, deep learning, ensemble methods
Outcome: accuracy, precision, recall, F-measure, AUC etc

Research Questions:
RQ1: what ML techniques have been used for SDP?
RQ2: what datasets are most commonly used for training and evaluating SDP models?
RQ3: what performance metrics are used to evaluate SDP models?
RQ4: what feature selection or preprocessing techniques are applied?
Rq5: what are the main findings and trends in model performance over time?
RQ5: what are the identified threats to validity and open challenges?




Inclusion Criteria (IC):
IC1: the study proposes or evaluates a ML approach for SDP
IC2: the paper reports quantitative results, e.g, accuracy, F1-measure etc
Ic3: the paper was published between 2015 and 2025

Exclusion Criteria (EC):
EC1: the paper focuses only on theoretical aspects without empirical evaluation 
EC2: teh paper focus is on defect localization, fault severity classification, not prediction
EC3: duplicate study or earlier paper of an extended version
EC4: full text not available

Search strategy: the search string is normally composed of concepts from (or related to) the RQs. Eg: 
Concept 1 (Domain): “software defect prediction”, “bug prediction”, “fault prediction”
Concept 2 (Approach): “machine learning”, “deep learning”, “neural network”, “data mining”, “classification”

("software defect prediction" OR "bug prediction" OR "fault prediction")
AND
("machine learning" OR "deep learning" OR "neural network" OR "data mining" OR "classification" OR "ensemble" OR "random forest" OR "support vector machine")



Databases to Search: IEEE Xplore, ACM Digital Library, SpringerLink, ScienceDirect (Elsevier), Scopus, Web of Science etc


Study selection procedure
Step1: Initial search - collect all results from databases
Step2: Remove duplicates
Step3: Scan titles and abstracts using IC/EC
Step4: Full-text review of remaining papers
Step5: Final inclusion list of papers

Example: 
Initial search - collect all results from databases: 1000 papers
Remove duplicates: 800 papers (remaining)
Scan titles and abstracts using IC/EC: 200 papers  (remaining)
Full-text review: 50 papers (remaining)
Final inclusion list of papers: the list of papers that will be included in the study, i.e., the 50 papers that remain after full-text review 
For each paper from the final list, you may use a data extraction form (e.g. excel) to extract relevant information like: publication year, conference/journal, authors, ML algorithms used, datasets, feature selection methods, metrics, results, tools, threats to validity, key findings
All this information could then be combined to see trends, draw charts etc.  



Reporting the results (possible structure of a SLR paper)
Introduction
Review Methodology: research questions, search strategy, Inclusion/exclusion criteria, data extraction and synthesis 
Results: overview of selected studies, algorithms used, datasets and metrics, trends and findings
Discussion: insights and implications, limitations and threats to validity
Conclusions and future work


Resources: Files “slr-ex1.pdf” and “slr-ex2.pdf” are two examples SLR papers. File “slr-guidelines.pdf” is a comprehensive guideline of how to perform a SLR. 


For REPORT2 you should perform the SLR steps as described above and/or in the “slr-guidelines.pdf” file. As you will see, conducting an SLR is a very time-intensive process: it requires an extensive literature review, and full SLR papers are very long. However, our goal at this point in time is not to produce a perfect full SLR paper, but rather to help you become familiar with the SLR process and to have a good start of a possible future SLR paper. This is why,  in Step4 from the Study selection procedure (see above) you should only perform a full text review of a number of papers that you feel comfortable with handling at this point in time; only these papers need to be included in your SLR report.



