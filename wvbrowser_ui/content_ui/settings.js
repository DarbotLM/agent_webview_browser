const messageHandler = event => {
    var message = event.data.message;
    var args = event.data.args;

    switch (message) {
        case commands.MG_CLEAR_CACHE:
            if (args.content && args.controls) {
                updateLabelForEntry('entry-cache', 'Cleared');
            } else {
                updateLabelForEntry('entry-cache', 'Try again');
            }
            break;
        case commands.MG_CLEAR_COOKIES:
            if (args.content && args.controls) {
                updateLabelForEntry('entry-cookies', 'Cleared');
            } else {
                updateLabelForEntry('entry-cookies', 'Try again');
            }
            break;
        case commands.MG_IMPORT_EDGE_DATA:
            if (args.pendingRestart) {
                updateLabelForEntry('entry-import-edge', 'Restarting');
            } else if (args.success) {
                updateLabelForEntry('entry-import-edge', 'Imported');
            } else {
                updateLabelForEntry('entry-import-edge', args.message || 'Approval required');
            }
            break;
        default:
            console.log(`Unexpected message: ${JSON.stringify(event.data)}`);
            break;
    }
};

function hideImportPrompt() {
    let promptOverlay = document.getElementById('overlay');
    if (promptOverlay) {
        promptOverlay.className = 'hidden';
    }
}

function showImportPrompt() {
    let promptOverlay = document.getElementById('overlay');
    if (promptOverlay) {
        promptOverlay.className = '';
    }
}

function addEntriesListeners() {
    let cacheEntry = document.getElementById('entry-cache');
    cacheEntry.addEventListener('click', function(e) {
        let message = {
            message: commands.MG_CLEAR_CACHE,
            args: {}
        };

        window.chrome.webview.postMessage(message);
    });

    let cookiesEntry = document.getElementById('entry-cookies');
    cookiesEntry.addEventListener('click', function(e) {
        let message = {
            message: commands.MG_CLEAR_COOKIES,
            args: {}
        };

        window.chrome.webview.postMessage(message);
    });

    let importEntry = document.getElementById('entry-import-edge');
    importEntry.addEventListener('click', function(e) {
        showImportPrompt();
    });

    let cancelPromptButton = document.getElementById('prompt-false');
    cancelPromptButton.addEventListener('click', function(e) {
        hideImportPrompt();
    });

    let approvePromptButton = document.getElementById('prompt-true');
    approvePromptButton.addEventListener('click', function(e) {
        hideImportPrompt();
        updateLabelForEntry('entry-import-edge', 'Requesting approval');

        let message = {
            message: commands.MG_IMPORT_EDGE_DATA,
            args: {}
        };

        window.chrome.webview.postMessage(message);
    });
}

function updateLabelForEntry(elementId, label) {
    let entryElement = document.getElementById(elementId);
    if (!entryElement) {
        console.log(`Element with id ${elementId} does not exist`);
        return;
    }

    let labelSpan = entryElement.querySelector(`.entry-value span`);

    if (!labelSpan) {
        console.log(`${elementId} does not have a label`);
        return;
    }

    labelSpan.textContent = label;
}

function init() {
    window.chrome.webview.addEventListener('message', messageHandler);
    addEntriesListeners();
}

init();
